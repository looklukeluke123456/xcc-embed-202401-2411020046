/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : tim.h
  * @brief          : TIM6（1 ms 应用节拍）与 TIM10（10 kHz PWM）
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __TIM_H
#define __TIM_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

extern TIM_HandleTypeDef htim6;
extern TIM_HandleTypeDef htim10;

void MX_TIM6_Init(void);
void MX_TIM10_Init(void);

#ifdef __cplusplus
}
#endif

#endif /* __TIM_H */
