/**
  ******************************************************************************
  * @file    app.h
  ******************************************************************************
  */
#ifndef __APP_H
#define __APP_H

#include "main.h"

void App_Init(void);
void App_Tick1ms(void);      /* TIM6 回调里调用 */
void App_Run(void);          /* 主循环反复调用，非阻塞 */

#endif
