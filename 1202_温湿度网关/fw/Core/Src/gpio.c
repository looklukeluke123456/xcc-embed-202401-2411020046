/**
  ******************************************************************************
  * @file    gpio.c
  * @brief   LED / 按键矩阵引脚初始化
  ******************************************************************************
  */
#include "gpio.h"
#include "board.h"

void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef g = {0};

  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOF_CLK_ENABLE();

  /* LED：PF0~PF7 推挽输出，高电平熄灭 */
  HAL_GPIO_WritePin(LED_PORT, LED_ALL_PINS, GPIO_PIN_SET);
  g.Pin   = LED_ALL_PINS;
  g.Mode  = GPIO_MODE_OUTPUT_PP;
  g.Pull  = GPIO_NOPULL;
  g.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LED_PORT, &g);

  /* 键盘行线：推挽输出，默认全高 */
  HAL_GPIO_WritePin(KEY_ROW_PORT, KEY_ROW_PINS, GPIO_PIN_SET);
  g.Pin   = KEY_ROW_PINS;
  g.Mode  = GPIO_MODE_OUTPUT_PP;
  g.Pull  = GPIO_NOPULL;
  g.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(KEY_ROW_PORT, &g);

  /* 键盘列线：输入上拉 */
  g.Pin  = KEY_COL_PINS;
  g.Mode = GPIO_MODE_INPUT;
  g.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(KEY_COL_PORT, &g);
}
