/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : gpio.c
  * @brief          : 按键与键盘行线初始化（PF6 的复用配置在 tim.c 的 PWM MspInit）
  ******************************************************************************
  */
/* USER CODE END Header */

#include "gpio.h"
#include "tim.h"

/**
  * @brief  PE0 下降沿中断；PE4 输出低（配合 P8 跳线把 K1 所在行接地）；
  *         PE5/PE6 上拉，避免另两行的按键把 PE0 误拉低
  */
void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOE_CLK_ENABLE();

  /* PE4：K1 所在行，输出低（若板子已用 P8 的 2-3 脚短接接地，这里等效是冗余保险） */
  HAL_GPIO_WritePin(KEY_ROW_PORT, KEY_ROW_PIN, GPIO_PIN_RESET);
  GPIO_InitStruct.Pin   = KEY_ROW_PIN;
  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull  = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(KEY_ROW_PORT, &GPIO_InitStruct);

  /* PE5、PE6：另外两行，上拉让它们保持高，不参与本次实验 */
  GPIO_InitStruct.Pin  = KEY_ROW_OTHER;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(KEY_ROW_PORT, &GPIO_InitStruct);

  /* PE0：K1，上拉输入 + 下降沿中断 */
  GPIO_InitStruct.Pin  = KEY_PIN;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(KEY_PORT, &GPIO_InitStruct);

  HAL_NVIC_SetPriority(EXTI0_IRQn, 5U, 0U);
  HAL_NVIC_EnableIRQ(EXTI0_IRQn);
}
