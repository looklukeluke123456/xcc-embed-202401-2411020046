/**
  ******************************************************************************
  * @file    board.h
  * @brief   火星 STM32F407ZET6 开发板引脚与全局配置
  ******************************************************************************
  * 引脚依据开发板丝印：
  *   DHT11  -> PC13
  *   USART1 -> PA9(TX) / PA10(RX)，经板载 USB 串口桥
  *   按键   -> 3×4 矩阵：行 PE4~PE6（输出），列 PE0~PE3（输入上拉）
  *   LED    -> PF0~PF7，低电平点亮
  ******************************************************************************
  */
#ifndef __BOARD_H
#define __BOARD_H

#include "main.h"

/* ---- DHT11 ---- */
#define DHT_PORT        GPIOC
#define DHT_PIN         GPIO_PIN_13
#define DHT_GPIO_CLK()  __HAL_RCC_GPIOC_CLK_ENABLE()

/* ---- 按键矩阵 ---- */
#define KEY_ROW_PORT    GPIOE
#define KEY_ROW_PINS    (GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6)
#define KEY_COL_PORT    GPIOE
#define KEY_COL_PINS    (GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3)

/* ---- LED ---- */
#define LED_PORT        GPIOF
#define LED_ALL_PINS    0x00FFu

#define UART_BAUD       115200u

#endif /* __BOARD_H */
