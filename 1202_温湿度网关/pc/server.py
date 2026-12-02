#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
温湿度网关：串口 -> 缓存 -> HTTP -> 手机网页

用法：
    python server.py --port COM5 --baud 115200 --http 8765
    python server.py --list            # 列出串口
    python server.py --sim             # 无硬件，用模拟数据联调网页

协议（与固件一致，ASCII 文本行，CRLF 结尾）：
    上行  ENV,<温度>,<湿度>,<设备毫秒>,<序号>
          ERR,<来源>,<原因>
          ACK,<命令>
          TIME,YYYY-MM-DD HH:MM:SS
    下行  7 字节：年(后两位) 月 日 时 分 秒 0x0A，均为二进制
          校时前先发 8 个 0xFF 复位设备的分帧状态
"""

import argparse
import json
import os
import sys
import threading
import time
from collections import deque
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse

HERE = os.path.dirname(os.path.abspath(__file__))

# 优先使用随包的串口库，免安装
sys.path.insert(0, os.path.join(HERE, "vendor"))

try:
    import serial
    from serial.tools import list_ports
except ImportError:  # pragma: no cover
    serial = None
    list_ports = None

HERE = os.path.dirname(os.path.abspath(__file__))
WEB_DIR = os.path.join(HERE, "web")


STALE_MS = 7000          # 超过 7 s 无有效样本 -> 过期
HISTORY_MAX = 180        # 历史样本上限，重启不保留
SYNC_TIMEOUT = 3.0       # 等 ACK,TIME 的时间


class Store:
    """串口线程写、HTTP 线程读的共享状态。"""

    def __init__(self):
        self.lock = threading.Lock()
        self.sample = None            # {"t":.., "h":.., "ms":.., "seq":..}
        self.rx_time = None           # PC 收到该样本的时间
        self.device_time = None       # 设备上报的日期时间字符串
        self.status = "disconnected"  # ok / stale / sensor_error / disconnected
        self.error = ""
        self.history = deque(maxlen=HISTORY_MAX)
        self.port = ""
        self.mode = "real"
        self.last_sync = None         # {"ok":bool,"msg":str,"at":float}
        self.rx_count = 0
        self.bad_lines = 0
        self.started = time.time()

    def snapshot(self):
        with self.lock:
            age = None if self.rx_time is None else (time.time() - self.rx_time) * 1000.0
            status = self.status
            if self.sample is not None:
                if age is not None and age > STALE_MS:
                    status = "stale"
            return {
                "mode": self.mode,
                "port": self.port,
                "status": status,
                "age_ms": None if age is None else int(age),
                "stale_after_ms": STALE_MS,
                "error": self.error,
                "sample": self.sample,
                "rx_time": _fmt_ts(self.rx_time),
                "device_time": self.device_time,
                "history": list(self.history),
                "history_max": HISTORY_MAX,
                "last_sync": self.last_sync,
                "rx_count": self.rx_count,
                "bad_lines": self.bad_lines,
                "server_time": _fmt_ts(time.time()),
            }


def _fmt_ts(ts):
    if ts is None:
        return None
    return datetime.fromtimestamp(ts).strftime("%Y-%m-%d %H:%M:%S")


class Link:
    """串口收发 + 协议解析。"""

    def __init__(self, store, port, baud, sim):
        self.store = store
        self.port = port
        self.baud = baud
        self.sim = sim
        self.ser = None
        self.tx_lock = threading.Lock()
        self.sync_evt = threading.Event()
        self.sync_result = None
        self._stop = False

    # ---------- 打开 / 重连 ----------
    def _open(self):
        if self.sim:
            self.store.status = "ok"
            return True
        try:
            self.ser = serial.Serial(self.port, self.baud, timeout=0.2)
            self.ser.reset_input_buffer()
            with self.store.lock:
                self.store.status = "ok"
                self.store.error = ""
            log("串口已打开 %s @ %d" % (self.port, self.baud))
            return True
        except Exception as exc:
            self.ser = None
            with self.store.lock:
                self.store.status = "disconnected"
                self.store.error = "串口打开失败: %s" % exc
            return False

    def _close(self):
        if self.ser:
            try:
                self.ser.close()
            except Exception:
                pass
        self.ser = None

    # ---------- 收 ----------
    def reader(self):
        if self.sim:
            self._sim_loop()
            return

        buf = bytearray()
        while not self._stop:
            if self.ser is None:
                if not self._open():
                    time.sleep(1.0)
                    continue
            try:
                chunk = self.ser.read(64)
            except Exception as exc:
                log("读串口异常，准备重连: %s" % exc)
                with self.store.lock:
                    self.store.status = "disconnected"
                    self.store.error = "串口断开"
                self._close()
                time.sleep(0.5)
                continue

            if not chunk:
                continue
            buf.extend(chunk)
            while b"\n" in buf:
                raw, _, rest = bytes(buf).partition(b"\n")
                buf = bytearray(rest)
                line = raw.strip().decode("ascii", "ignore")
                if line:
                    self.handle_line(line)

    def _sim_loop(self):
        import math
        t0 = time.time()
        seq = 0
        while not self._stop:
            seq += 1
            el = time.time() - t0
            temp = 24.0 + 3.0 * math.sin(el / 20.0)
            humi = 55.0 + 8.0 * math.sin(el / 33.0 + 1.2)
            ms = int(el * 1000)
            self.handle_line("ENV,%.1f,%.1f,%d,%d" % (temp, humi, ms, seq))
            time.sleep(2.0)

    # ---------- 解析 ----------
    def handle_line(self, line):
        parts = line.split(",")
        head = parts[0].strip().upper()
        now = time.time()

        if head == "ENV" and len(parts) >= 3:
            try:
                t = float(parts[1])
                h = float(parts[2])
            except ValueError:
                self._bad(line)
                return
            ms = _toint(parts[3]) if len(parts) > 3 else None
            seq = _toint(parts[4]) if len(parts) > 4 else None
            with self.store.lock:
                self.store.sample = {"t": t, "h": h, "ms": ms, "seq": seq}
                self.store.rx_time = now
                self.store.status = "ok"
                self.store.error = ""
                self.store.rx_count += 1
                self.store.history.append({"ts": _fmt_ts(now), "t": t, "h": h})
            return

        if head == "ERR" and len(parts) >= 2:
            src = parts[1]
            code = parts[2] if len(parts) > 2 else ""
            with self.store.lock:
                if src.upper() == "DHT":
                    # 传感器失败：保留旧值，只标错
                    self.store.status = "sensor_error"
                self.store.error = "设备错误 %s/%s" % (src, code)
            if src.upper() == "TIME":
                self.sync_result = (False, "设备拒绝: %s" % code)
                self.sync_evt.set()
            return

        if head == "ACK":
            what = parts[1].strip().upper() if len(parts) > 1 else ""
            with self.store.lock:
                self.store.error = ""
            if what == "TIME":
                self.sync_result = (True, "设备已确认校时")
                self.sync_evt.set()
            return

        if head == "TIME" and len(parts) >= 2:
            with self.store.lock:
                self.store.device_time = parts[1].strip()
            return

        self._bad(line)

    def _bad(self, line):
        with self.store.lock:
            self.store.bad_lines += 1
        log("无法解析: %r" % line[:80])

    # ---------- 发 ----------
    def _write(self, data):
        if self.sim:
            return True
        if self.ser is None:
            return False
        with self.tx_lock:
            try:
                self.ser.write(data)
                self.ser.flush()
                return True
            except Exception as exc:
                log("写串口失败: %s" % exc)
                with self.store.lock:
                    self.store.status = "disconnected"
                    self.store.error = "串口写入失败"
                self._close()
                return False

    def request_sync(self, when=None):
        """把校时请求排进队列（HTTP 202 只代表排队）。"""
        when = when or datetime.now()
        self.sync_evt.clear()
        self.sync_result = None

        def worker():
            # 1) 8 个 0xFF 复位设备分帧状态
            for _ in range(8):
                if not self._write(b"\xff"):
                    self.sync_result = (False, "串口不可用")
                    self.sync_evt.set()
                    return
                time.sleep(0.01)
            # 2) 7 字节：年 月 日 时 分 秒 换行
            frame = bytes([
                when.year % 100, when.month, when.day,
                when.hour, when.minute, when.second, 0x0A,
            ])
            ok = self._write(frame)
            if not ok:
                self.sync_result = (False, "串口不可用")
                self.sync_evt.set()
                return
            # 3) 等 ACK,TIME / ERR,TIME
            if self.sync_evt.wait(SYNC_TIMEOUT):
                ok2, msg = self.sync_result or (False, "未知")
            else:
                ok2, msg = False, "等待设备确认超时"
            with self.store.lock:
                self.store.last_sync = {"ok": ok2, "msg": msg, "at": time.time()}
            log("校时结果: %s / %s" % (ok2, msg))

        threading.Thread(target=worker, daemon=True).start()
        return {"queued": True, "frame_time": when.strftime("%Y-%m-%d %H:%M:%S")}

    def stop(self):
        self._stop = True
        self._close()


def _toint(s):
    try:
        return int(s)
    except ValueError:
        return None


def log(msg):
    print("[%s] %s" % (datetime.now().strftime("%H:%M:%S"), msg), flush=True)


class Handler(BaseHTTPRequestHandler):
    store = None
    link = None

    def log_message(self, fmt, *args):
        pass

    def _send(self, code, body, ctype="application/json; charset=utf-8"):
        if isinstance(body, (dict, list)):
            body = json.dumps(body, ensure_ascii=False).encode("utf-8")
        elif isinstance(body, str):
            body = body.encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        path = urlparse(self.path).path
        if path in ("/", "/index.html"):
            self._serve_index()
        elif path == "/api/state":
            self._send(200, self.store.snapshot())
        elif path == "/api/health":
            self._send(200, {"ok": True, "uptime_s": int(time.time() - self.store.started)})
        else:
            self._send(404, {"error": "not found"})

    def do_POST(self):
        path = urlparse(self.path).path
        if path == "/api/sync":
            info = self.link.request_sync()
            self._send(202, {"queued": True, "frame_time": info["frame_time"]})
        else:
            self._send(404, {"error": "not found"})

    def _serve_index(self):
        index = os.path.join(WEB_DIR, "index.html")
        try:
            with open(index, "rb") as fh:
                self._send(200, fh.read(), "text/html; charset=utf-8")
        except OSError:
            self._send(500, "web/index.html 缺失", "text/plain; charset=utf-8")


def main():
    ap = argparse.ArgumentParser(description="温湿度串口网关")
    ap.add_argument("--port", default="COM5", help="串口号，例如 COM5")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--http", type=int, default=8765, help="HTTP 端口，默认 8765")
    ap.add_argument("--sim", action="store_true", help="模拟模式，不需要硬件")
    ap.add_argument("--list", action="store_true", help="列出串口后退出")
    args = ap.parse_args()

    if args.list:
        if list_ports is None:
            print("需要先安装 pyserial: pip install pyserial")
            return 1
        for p in list_ports.comports():
            print("%-8s %s" % (p.device, p.description))
        return 0

    if serial is None:
        print("缺少 pyserial，请先执行:  pip install pyserial")
        return 1

    store = Store()
    store.port = "SIM" if args.sim else args.port
    store.mode = "sim" if args.sim else "real"
    link = Link(store, args.port, args.baud, args.sim)
    Handler.store = store
    Handler.link = link

    threading.Thread(target=link.reader, daemon=True).start()

    srv = ThreadingHTTPServer(("0.0.0.0", args.http), Handler)
    host_ip = _local_ip()
    log("网关已启动：本机 http://127.0.0.1:%d/   手机 http://%s:%d/" % (args.http, host_ip, args.http))
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        link.stop()
        srv.server_close()
    return 0


def _local_ip():
    import socket
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect(("8.8.8.8", 80))
        ip = s.getsockname()[0]
        s.close()
        return ip
    except Exception:
        return "127.0.0.1"


if __name__ == "__main__":
    sys.exit(main())
