/**
  ******************************************************************************
  * @file    dht11.c
  * @brief   DHT11 单总线读取（PC13，DWT 计时，不占用定时器）
  ******************************************************************************
  * 时序要点：
  *   主机拉低 >=18 ms -> 释放 -> DHT 回应 80us 低 + 80us 高
  *   之后 40 位：每位 50us 低 + 高电平 26~28us(0) / 70us(1)
  ******************************************************************************
  */
#include "dht11.h"
#include "board.h"

static uint8_t s_dwt_ready = 0u;

static void DWT_Init(void)
{
  if (s_dwt_ready != 0u)
  {
    return;
  }
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0u;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
  s_dwt_ready = 1u;
}

static void delay_us(uint32_t us)
{
  uint32_t start = DWT->CYCCNT;
  uint32_t ticks = us * (SystemCoreClock / 1000000u);

  while ((DWT->CYCCNT - start) < ticks)
  {
    /* busy wait */
  }
}

static void pin_output(void)
{
  GPIO_InitTypeDef g = {0};

  g.Pin   = DHT_PIN;
  g.Mode  = GPIO_MODE_OUTPUT_PP;
  g.Pull  = GPIO_NOPULL;
  g.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(DHT_PORT, &g);
}

static void pin_input(void)
{
  GPIO_InitTypeDef g = {0};

  g.Pin  = DHT_PIN;
  g.Mode = GPIO_MODE_INPUT;
  g.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(DHT_PORT, &g);
}

/* 等待引脚变成指定电平，超时返回 0 */
static uint8_t wait_level(GPIO_PinState level, uint32_t timeout_us)
{
  uint32_t t = 0u;

  while (HAL_GPIO_ReadPin(DHT_PORT, DHT_PIN) != level)
  {
    delay_us(1u);
    if (++t > timeout_us)
    {
      return 0u;
    }
  }
  return 1u;
}

void DHT11_Init(void)
{
  DWT_Init();
  DHT_GPIO_CLK();
  pin_input();
}

DHT_Status DHT11_Read(uint8_t *temp, uint8_t *humi)
{
  uint8_t data[5] = {0u, 0u, 0u, 0u, 0u};
  uint8_t i;
  uint8_t bit;

  /* 1. 起始信号：拉低 18 ms，再释放 */
  pin_output();
  HAL_GPIO_WritePin(DHT_PORT, DHT_PIN, GPIO_PIN_RESET);
  HAL_Delay(18u);
  HAL_GPIO_WritePin(DHT_PORT, DHT_PIN, GPIO_PIN_SET);
  delay_us(30u);
  pin_input();

  /* 2. 应答：DHT 拉低 80us 再拉高 80us */
  if (wait_level(GPIO_PIN_RESET, 100u) == 0u)
  {
    return DHT_ERR_NO_RESPONSE;
  }
  if (wait_level(GPIO_PIN_SET, 100u) == 0u)
  {
    return DHT_ERR_TIMEOUT;
  }
  if (wait_level(GPIO_PIN_RESET, 100u) == 0u)
  {
    return DHT_ERR_TIMEOUT;
  }

  /* 3. 40 位数据，高位先出 */
  for (i = 0u; i < 40u; i++)
  {
    if (wait_level(GPIO_PIN_SET, 100u) == 0u)   /* 50us 低电平结束 */
    {
      return DHT_ERR_TIMEOUT;
    }
    delay_us(40u);                              /* 40us 后仍为高 -> 1 */

    bit = (HAL_GPIO_ReadPin(DHT_PORT, DHT_PIN) == GPIO_PIN_SET) ? 1u : 0u;

    if (wait_level(GPIO_PIN_RESET, 100u) == 0u) /* 等本位高电平结束 */
    {
      return DHT_ERR_TIMEOUT;
    }

    data[i / 8u] = (uint8_t)((data[i / 8u] << 1u) | bit);
  }

  /* 4. 校验：湿度整数 + 温度整数 + 保留 = 校验和 */
  if ((uint8_t)(data[0] + data[1] + data[2] + data[3]) != data[4])
  {
    return DHT_ERR_CHECKSUM;
  }

  *humi = data[0];
  *temp = data[2];
  return DHT_OK;
}
