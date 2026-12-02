/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : stm32f4xx_hal_msp.c
  * @brief          : 全局 MSP 初始化（外设级 MSP 在 tim.c 里）
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"

void HAL_MspInit(void)
{
  __HAL_RCC_SYSCFG_CLK_ENABLE();
  __HAL_RCC_PWR_CLK_ENABLE();

  HAL_NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);
}
