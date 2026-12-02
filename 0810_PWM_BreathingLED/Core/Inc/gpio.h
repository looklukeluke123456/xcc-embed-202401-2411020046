/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : gpio.h
  * @brief          : 引脚定义
  ******************************************************************************
  *   LED   ：L7 -> PF6，低电平点亮，复用为 TIM10_CH1 (AF3)
  *   按键  ：K1  -> PE0，上拉输入，按下为低，下降沿中断
  *   键盘行：K1 所在行由 P8 的 2、3 脚短接接地；PE4 也可输出低作为备份，
  *           另外两行 PE5/PE6 上拉，保证 K5~K12 不会误触发 PE0
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __GPIO_H
#define __GPIO_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* LED（复用输出，真正的方向/复用配置在 stm32f4xx_hal_msp.c 的 PWM MspInit 里） */
#define LED_PORT        GPIOF
#define LED_PIN         GPIO_PIN_6
#define LED_TIM_CH      TIM_CHANNEL_1

/* 按键 */
#define KEY_PORT        GPIOE
#define KEY_PIN         GPIO_PIN_0

/* 键盘行线 */
#define KEY_ROW_PORT    GPIOE
#define KEY_ROW_PIN     GPIO_PIN_4      /* K1 所在行 */
#define KEY_ROW_OTHER   (GPIO_PIN_5 | GPIO_PIN_6)

void MX_GPIO_Init(void);

#ifdef __cplusplus
}
#endif

#endif /* __GPIO_H */
