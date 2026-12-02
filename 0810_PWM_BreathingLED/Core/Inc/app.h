/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : app.h
  * @brief          : 灯效与按键处理（中断只记事件，主循环做消抖与切换）
  ******************************************************************************
  * 可配置项（都在本文件里，改完重新编译即可）：
  *   DEMO_FIXED_DUTY   1 = 固定占空比测试，停用三种灯效
  *   DEMO_FIXED_CCR    测试用的 CCR1 值（0 / 200 / 400 / 800）
  *   DEMO_AUTO_STEP    1 = 每 2 s 自动换下一档，方便录视频
  *   BREATH_PERIOD_4S  1 = 呼吸周期改为约 4 s（默认 0，约 2 s）
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __APP_H
#define __APP_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* ---------------- 实验参数 ---------------- */

/* 基础呼吸：每 5 ms 变 4，0~800，单程 200 步 -> 1 s，完整 2 s */
#define BREATH_PERIOD_4S     0

#if (BREATH_PERIOD_4S != 0)
  #define BREATH_INTERVAL_MS   10U   /* 4 s 版：间隔翻倍，步长不变 */
#else
  #define BREATH_INTERVAL_MS   5U    /* 2 s 版 */
#endif
#define BREATH_STEP          4U

#define BLINK_INTERVAL_MS    500U    /* 闪烁：500 ms 翻一次，完整 1 s */
#define CCR_MAX              800U    /* ARR=799，计数 0~799，共 800 格 */
#define KEY_DEBOUNCE_MS      20U     /* 连续 20 ms 低/高才确认 */

/* ---------------- 固定占空比测试 ---------------- */
#define DEMO_FIXED_DUTY      0
#define DEMO_FIXED_CCR       400U
#define DEMO_AUTO_STEP       1

/* ---------------- 接口 ---------------- */
void App_Init(void);
void App_Run(void);            /* 主循环反复调用，非阻塞 */
void App_Tick1ms(void);        /* TIM6 更新中断里调用 */
void App_NotifyKeyEdge(void);  /* EXTI0 回调里调用 */

#ifdef __cplusplus
}
#endif

#endif /* __APP_H */
