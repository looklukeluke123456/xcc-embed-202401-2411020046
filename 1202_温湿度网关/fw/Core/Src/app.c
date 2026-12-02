/**
  ******************************************************************************
  * @file    app.c
  * @brief   采样、软件时钟、按键调时、串口协议
  ******************************************************************************
  * 时间：基础版不使用 RTC，上电从 2026-01-01 00:00:00 开始，靠 TIM6 的 1 ms
  *       节拍累加；复位回到初值，不跨日保持。
  * 上报：每 2 s 采样一次，成功发 ENV，失败发 ERR（10 s 内不重复刷屏）。
  * 校时：收 7 字节帧 -> 合法性检查 -> 回 TIME + ACK,TIME；非法回 ERR,TIME,INVALID。
  ******************************************************************************
  */
#include "app.h"
#include "board.h"
#include "dht11.h"
#include "usart.h"
#include <stdio.h>

#define SAMPLE_PERIOD_MS   2000u
#define KEY_SCAN_MS          20u
#define ERR_REPORT_MS     10000u

typedef struct
{
  uint16_t year;
  uint8_t  mon;
  uint8_t  day;
  uint8_t  hh;
  uint8_t  mm;
  uint8_t  ss;
} Clock;

static volatile uint32_t s_ms;
static Clock   s_clock = { 2026u, 1u, 1u, 0u, 0u, 0u };

static uint32_t s_last_sample;
static uint32_t s_last_key_scan;
static uint32_t s_last_err_report;
static uint32_t s_last_second;

static uint8_t  s_temp = 0u;
static uint8_t  s_humi = 0u;
static uint8_t  s_have_sample = 0u;
static uint16_t s_seq = 0u;
static uint8_t  s_key_stable = 0u;      /* 上一次稳定键值，0=无 */

static uint8_t Key_Scan(void);
static void   Key_Handle(uint8_t key);
static void   Clock_AddSecond(void);
static void   Clock_Format(char *buf, uint16_t len);
static uint8_t Frame_Apply(const uint8_t *f);

void App_Init(void)
{
  char buf[24];

  s_ms = 0u;
  s_last_second = 0u;
  s_last_sample = 0u;
  s_last_key_scan = 0u;
  s_last_err_report = 0u;

  DHT11_Init();

  Clock_Format(buf, sizeof(buf));
  USART_Sendf("TIME,%s\r\n", buf);     /* 上电先报一次当前时间 */
}

void App_Tick1ms(void)
{
  s_ms++;
}

void App_Run(void)
{
  uint32_t now = s_ms;
  uint8_t frame[7];
  uint8_t key;

  /* ---- 软件时钟：每 1000 个节拍进 1 秒 ---- */
  if ((now - s_last_second) >= 1000u)
  {
    s_last_second = now;
    Clock_AddSecond();
  }

  /* ---- 按键扫描 ---- */
  if ((now - s_last_key_scan) >= KEY_SCAN_MS)
  {
    s_last_key_scan = now;
    key = Key_Scan();
    if (key != s_key_stable)
    {
      s_key_stable = key;
      if (key != 0u)
      {
        Key_Handle(key);
      }
    }
  }

  /* ---- 周期采样 ---- */
  if ((now - s_last_sample) >= SAMPLE_PERIOD_MS)
  {
    uint8_t t = 0u;
    uint8_t h = 0u;
    DHT_Status st;

    s_last_sample = now;
    st = DHT11_Read(&t, &h);

    if (st == DHT_OK)
    {
      s_temp = t;
      s_humi = h;
      s_have_sample = 1u;
      s_seq++;

      USART_Sendf("ENV,%u,%u,%lu,%u\r\n",
                  (unsigned)t, (unsigned)h,
                  (unsigned long)now, (unsigned)s_seq);
    }
    else if ((now - s_last_err_report) >= ERR_REPORT_MS)
    {
      s_last_err_report = now;
      USART_Sendf("ERR,DHT,%u\r\n", (unsigned)st);
    }
  }

  /* ---- 下行 7 字节帧 ---- */
  if (USART_PollFrame(frame) != 0u)
  {
    if (Frame_Apply(frame) != 0u)
    {
      char buf[24];
      Clock_Format(buf, sizeof(buf));
      USART_Sendf("TIME,%s\r\n", buf);
      USART_Send("ACK,TIME\r\n");
    }
    else
    {
      USART_Send("ERR,TIME,INVALID\r\n");
    }
  }

  /* ---- 心跳：PF7 每秒翻转 ---- */
  if ((now / 1000u) != ((now - 1u) / 1000u))
  {
    HAL_GPIO_TogglePin(LED_PORT, GPIO_PIN_7);
  }
}

/* ============================ 按键 ============================ */

/**
  * @brief 逐行拉低扫描，返回 1~12，无键返回 0
  * @note  行序补偿：PE4/PE5/PE6 对应的物理行是第 3/1/2 行
  */
static uint8_t Key_Scan(void)
{
  static const uint8_t row_map[3] = { 2u, 0u, 1u };
  static const uint8_t key_tab[3][4] =
  {
    {  9u, 10u, 11u, 12u },
    {  1u,  2u,  3u,  4u },
    {  5u,  6u,  7u,  8u }
  };
  uint8_t row;
  uint8_t col;
  uint8_t level;
  volatile uint8_t dummy;

  for (row = 0u; row < 3u; row++)
  {
    GPIOE->ODR |= 0x0070u;                      /* 三行先拉高 */
    GPIOE->ODR &= ~(1u << (row + 4u));          /* 只拉低当前行 */
    for (dummy = 0u; dummy < 20u; dummy++) { __NOP(); }

    level = (uint8_t)(GPIOE->IDR & 0x000Fu);
    if (level != 0x0Fu)
    {
      for (col = 0u; col < 4u; col++)
      {
        if ((level & (1u << col)) == 0u)
        {
          return key_tab[row_map[row]][col];
        }
      }
    }
  }

  GPIOE->ODR |= 0x0070u;
  return 0u;
}

/**
  * @brief K1/K2 调时，K3 秒清零
  */
static void Key_Handle(uint8_t key)
{
  if (key == 1u)
  {
    s_clock.hh = (uint8_t)((s_clock.hh + 1u) % 24u);
  }
  else if (key == 2u)
  {
    s_clock.mm = (uint8_t)((s_clock.mm + 1u) % 60u);
    s_clock.ss = 0u;
  }
  else if (key == 3u)
  {
    s_clock.ss = 0u;
  }
  else
  {
    return;
  }

  {
    char buf[24];
    Clock_Format(buf, sizeof(buf));
    USART_Sendf("TIME,%s\r\n", buf);
  }
}

/* ============================ 时钟 ============================ */

static void Clock_AddSecond(void)
{
  static const uint8_t mdays[12] = { 31u, 28u, 31u, 30u, 31u, 30u,
                                     31u, 31u, 30u, 31u, 30u, 31u };
  uint8_t dim;

  s_clock.ss++;
  if (s_clock.ss < 60u)
  {
    return;
  }
  s_clock.ss = 0u;
  s_clock.mm++;
  if (s_clock.mm < 60u)
  {
    return;
  }
  s_clock.mm = 0u;
  s_clock.hh++;
  if (s_clock.hh < 24u)
  {
    return;
  }
  s_clock.hh = 0u;
  s_clock.day++;

  dim = mdays[s_clock.mon - 1u];
  if ((s_clock.mon == 2u) &&
      ((s_clock.year % 4u) == 0u) && (((s_clock.year % 100u) != 0u) || ((s_clock.year % 400u) == 0u)))
  {
    dim = 29u;
  }
  if (s_clock.day > dim)
  {
    s_clock.day = 1u;
    s_clock.mon++;
    if (s_clock.mon > 12u)
    {
      s_clock.mon = 1u;
      s_clock.year++;
    }
  }
}

static void Clock_Format(char *buf, uint16_t len)
{
  if ((buf == 0) || (len == 0u))
  {
    return;
  }
  (void)snprintf(buf, len, "%04u-%02u-%02u %02u:%02u:%02u",
                 (unsigned)s_clock.year, (unsigned)s_clock.mon, (unsigned)s_clock.day,
                 (unsigned)s_clock.hh, (unsigned)s_clock.mm, (unsigned)s_clock.ss);
}

/**
  * @brief 校时帧：年(00~99) 月 日 时 分 秒 0x0A
  * @retval 1 = 合法并已写入；0 = 非法，原时钟不动
  */
static uint8_t Frame_Apply(const uint8_t *f)
{
  uint16_t year = (uint16_t)(2000u + f[0]);
  static const uint8_t mdays[12] = { 31u, 28u, 31u, 30u, 31u, 30u,
                                     31u, 31u, 30u, 31u, 30u, 31u };
  uint8_t dim;

  if ((f[1] < 1u) || (f[1] > 12u))   { return 0u; }
  if ((f[3] > 23u) || (f[4] > 59u) || (f[5] > 59u)) { return 0u; }

  dim = mdays[f[1] - 1u];
  if ((f[1] == 2u) && ((year % 4u) == 0u) && (((year % 100u) != 0u) || ((year % 400u) == 0u)))
  {
    dim = 29u;
  }
  if ((f[2] < 1u) || (f[2] > dim))   { return 0u; }

  s_clock.year = year;
  s_clock.mon  = f[1];
  s_clock.day  = f[2];
  s_clock.hh   = f[3];
  s_clock.mm   = f[4];
  s_clock.ss   = f[5];
  return 1u;
}
