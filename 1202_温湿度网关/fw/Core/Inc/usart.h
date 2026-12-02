/**
  ******************************************************************************
  * @file    usart.h
  ******************************************************************************
  */
#ifndef __USART_H
#define __USART_H

#include "main.h"

extern UART_HandleTypeDef huart1;

void    USART_Init(void);
void    USART_Send(const char *text);
void    USART_Sendf(const char *fmt, ...);
uint8_t USART_PollFrame(uint8_t *frame);   /* 取到完整 7 字节帧返回 1 */

#endif
