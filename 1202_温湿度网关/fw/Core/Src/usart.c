/**
  ******************************************************************************
  * @file    usart.c
  * @brief   USART1：115200 8N1 + 中断接收 + 7 字节下行分帧
  ******************************************************************************
  * 下行帧（PC -> 板）：年 月 日 时 分 秒 0x0A 共 7 字节，二进制
  * 重同步：收到 0xFF 立即清空已缓存字节（0xFF 不可能是合法字段）
  ******************************************************************************
  */
#include "usart.h"
#include "board.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

UART_HandleTypeDef huart1;

#define RX_RING_SIZE   256u
#define FRAME_LEN      7u

static volatile uint8_t s_ring[RX_RING_SIZE];
static volatile uint16_t s_head = 0u;
static volatile uint16_t s_tail = 0u;
static uint8_t s_rx_byte;
static uint8_t s_frame[FRAME_LEN];
static uint8_t s_frame_len = 0u;

void USART_Init(void)
{
  GPIO_InitTypeDef g = {0};

  __HAL_RCC_USART1_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  g.Pin       = GPIO_PIN_9 | GPIO_PIN_10;
  g.Mode      = GPIO_MODE_AF_PP;
  g.Pull      = GPIO_PULLUP;
  g.Speed     = GPIO_SPEED_FREQ_HIGH;
  g.Alternate = GPIO_AF7_USART1;
  HAL_GPIO_Init(GPIOA, &g);

  huart1.Instance          = USART1;
  huart1.Init.BaudRate     = UART_BAUD;
  huart1.Init.WordLength   = UART_WORDLENGTH_8B;
  huart1.Init.StopBits     = UART_STOPBITS_1;
  huart1.Init.Parity       = UART_PARITY_NONE;
  huart1.Init.Mode         = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;

  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }

  HAL_NVIC_SetPriority(USART1_IRQn, 6u, 0u);
  HAL_NVIC_EnableIRQ(USART1_IRQn);

  HAL_UART_Receive_IT(&huart1, &s_rx_byte, 1u);
}

void HAL_UART_MspInit(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    __HAL_RCC_USART1_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
  }
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  uint16_t next;

  if (huart->Instance != USART1)
  {
    return;
  }

  next = (uint16_t)((s_head + 1u) % RX_RING_SIZE);
  if (next != s_tail)                 /* 满则丢弃，不阻塞中断 */
  {
    s_ring[s_head] = s_rx_byte;
    s_head = next;
  }

  HAL_UART_Receive_IT(&huart1, &s_rx_byte, 1u);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    __HAL_UART_CLEAR_OREFLAG(huart);
    HAL_UART_Receive_IT(&huart1, &s_rx_byte, 1u);
  }
}

void USART_Send(const char *text)
{
  HAL_UART_Transmit(&huart1, (uint8_t *)text, (uint16_t)strlen(text), 200u);
}

void USART_Sendf(const char *fmt, ...)
{
  char buf[128];
  va_list ap;
  int n;

  va_start(ap, fmt);
  n = vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);

  if (n > 0)
  {
    if ((size_t)n > sizeof(buf) - 1u)
    {
      n = (int)(sizeof(buf) - 1u);
    }
    HAL_UART_Transmit(&huart1, (uint8_t *)buf, (uint16_t)n, 200u);
  }
}

/**
  * @brief 从环形缓冲区取字节分帧
  * @retval 1 = frame 里是完整 7 字节（第 7 字节为 0x0A）
  */
uint8_t USART_PollFrame(uint8_t *frame)
{
  uint8_t byte;
  uint8_t i;

  while (s_tail != s_head)
  {
    byte = s_ring[s_tail];
    s_tail = (uint16_t)((s_tail + 1u) % RX_RING_SIZE);

    if (byte == 0xFFu)
    {
      s_frame_len = 0u;              /* 重同步：丢掉半截帧 */
      continue;
    }

    s_frame[s_frame_len++] = byte;

    if (s_frame_len >= FRAME_LEN)
    {
      s_frame_len = 0u;
      if (s_frame[FRAME_LEN - 1u] == 0x0Au)
      {
        for (i = 0u; i < FRAME_LEN; i++)
        {
          frame[i] = s_frame[i];
        }
        return 1u;
      }
      /* 结尾不是换行：整帧作废，等待下一次 */
    }
  }
  return 0u;
}
