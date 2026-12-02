@echo off
chcp 65001 >nul
cd /d "%~dp0"

set "PORT=%~1"
if "%PORT%"=="" set "PORT=COM5"

echo ==========================================
echo  温湿度网关  串口 %PORT%   网页端口 8765
echo  本机访问: http://127.0.0.1:8765/
echo  手机访问: http://本机IP:8765/
echo ==========================================
echo.

python server.py --port %PORT% --baud 115200 --http 8765

echo.
echo 程序已退出。按任意键关闭窗口。
pause >nul
