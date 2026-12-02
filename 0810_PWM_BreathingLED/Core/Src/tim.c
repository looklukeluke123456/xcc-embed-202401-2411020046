/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : tim.c
  * @brief          : TIM6 1 ms 节拍 + TIM10 10 kHz PWM
  ******************************************************************************
  * 参数计算（APB1 = 42 MHz，APB2 = 84 MHz，两个总线上定时器时钟都 ×2）：
  *
  *   TIM6：输入 84 MHz
  *     计数频率 = 84 MHz / (83 + 1)  = 1 MHz      -> 1 µs 一格
  *     中断周期 = 1000 µs = (999 + 1) / 1 MHz     -> 1 ms
  *
  *   TIM10：输入 168 MHz
  *     计数频率 = 168 MHz / (20 + 1) = 8 MHz      -> 0.125 µs 一格
  *     PWM 周期 = (799 + 1) / 8 MHz  = 100 µs     -> 10 kHz
  *
  *   PWM1 + 输出低有效（OCPolarity_Low）：
  *     CCR1 = 0    -> 引脚一直高 -> LED 灭     （有效占空比 0 %）
  *     CCR1 = 200  -> 低电平占 200/800 = 25 %
  *     CCR1 = 400  -> 50 %
  *     CCR1 = 800  -> 引脚一直低 -> LED 全亮   （100 %）
  ******************************************************************************
  */
/* USER CODE END Header */

#include "tim.h"

TIM_HandleTypeDef htim6;
TIM_HandleTypeDef htim10;

/**
  * @brief TIM6：1 ms 应用节拍（HAL 的 SysTick 时基保持不变）
  */
void MX_TIM6_Init(void)
{
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  htim6.Instance               = TIM6;
  htim6.Init.Prescaler         = 84U - 1U;      /* 84 MHz -> 1 MHz */
  htim6.Init.CounterMode       = TIM_COUNTERMODE_UP;
  htim6.Init.Period            = 1000U - 1U;    /* 1 MHz -> 1 kHz（1 ms） */
  htim6.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;

  if (HAL_TIM_Base_Init(&htim6) != HAL_OK)
  {
    Error_Handler();
  }

  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode     = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim6, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief TIM10：10 kHz PWM，PF6 (AF3, TIM10_CH1) 输出
  */
void MX_TIM10_Init(void)
{
  TIM_OC_InitTypeDef sConfigOC = {0};

  htim10.Instance               = TIM10;
  htim10.Init.Prescaler         = 21U - 1U;     /* 168 MHz -> 8 MHz */
  htim10.Init.CounterMode       = TIM_COUNTERMODE_UP;
  htim10.Init.Period            = 800U - 1U;    /* 8 MHz -> 10 kHz */
  htim10.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
  htim10.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;

  if (HAL_TIM_PWM_Init(&htim10) != HAL_OK)
  {
    Error_Handler();
  }

  sConfigOC.OCMode     = TIM_OCMODE_PWM1;
  sConfigOC.Pulse      = 400U;                  /* 上电先给 50 %，App_Init 会覆盖 */
  sConfigOC.OCPolarity = TIM_OCPOLARITY_LOW;    /* 低电平有效：LED 低电平点亮 */
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;

  if (HAL_TIM_PWM_ConfigChannel(&htim10, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief TIM6 底层：时钟 + NVIC
  */
void HAL_TIM_Base_MspInit(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM6)
  {
    __HAL_RCC_TIM6_CLK_ENABLE();

    HAL_NVIC_SetPriority(TIM6_DAC_IRQn, 6U, 0U);
    HAL_NVIC_EnableIRQ(TIM6_DAC_IRQn);
  }
}

/**
  * @brief TIM10 底层：时钟 + PF6 复用为 AF3_TIM10
  */
void HAL_TIM_PWM_MspInit(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM10)
  {
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_TIM10_CLK_ENABLE();
    __HAL_RCC_GPIOF_CLK_ENABLE();

    GPIO_InitStruct.Pin       = GPIO_PIN_6;
    GPIO_InitStruct.Mode      = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull      = GPIO_NOPULL;
    GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF3_TIM10;
    HAL_GPIO_Init(GPIOF, &GPIO_InitStruct);
  }
}
