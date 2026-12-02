/**
  ******************************************************************************
  * @file    tim.c
  * @brief   TIM6：1 ms 应用节拍
  ******************************************************************************
  * APB1 = 42 MHz -> TIM6 时钟 84 MHz
  * PSC = 83  -> 1 MHz
  * ARR = 999 -> 1 kHz，即每 1 ms 一次更新中断
  ******************************************************************************
  */
#include "tim.h"

TIM_HandleTypeDef htim6;

void MX_TIM6_Init(void)
{
  htim6.Instance               = TIM6;
  htim6.Init.Prescaler         = 84u - 1u;
  htim6.Init.CounterMode       = TIM_COUNTERMODE_UP;
  htim6.Init.Period            = 1000u - 1u;
  htim6.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;

  if (HAL_TIM_Base_Init(&htim6) != HAL_OK)
  {
    Error_Handler();
  }
}

void HAL_TIM_Base_MspInit(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM6)
  {
    __HAL_RCC_TIM6_CLK_ENABLE();
    HAL_NVIC_SetPriority(TIM6_DAC_IRQn, 5u, 0u);
    HAL_NVIC_EnableIRQ(TIM6_DAC_IRQn);
  }
}
