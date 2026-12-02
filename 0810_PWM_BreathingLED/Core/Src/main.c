/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : 08-10_02_PWM_BreathingLED —— 常亮 / 闪烁 / 呼吸
  ******************************************************************************
  * 上电：常亮（CCR1 = 800）
  * K1  ：常亮 -> 闪烁 -> 呼吸 -> 常亮
  * 闪烁：500 ms 在 0 / 800 之间切换（完整周期 1 s）
  * 呼吸：每 5 ms 变 4，0~800（单程 1 s，完整 2 s）
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"
#include "tim.h"
#include "gpio.h"
#include "app.h"

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);

int main(void)
{
  HAL_Init();                 /* SysTick 作为 HAL 默认时基，不换成 TIM6 */
  SystemClock_Config();       /* HSI 16 MHz -> PLL -> 168 MHz */
  MX_GPIO_Init();             /* PE0 下降沿中断 + 键盘行电平 */
  MX_TIM6_Init();             /* 1 ms 应用节拍 */
  MX_TIM10_Init();            /* 10 kHz PWM，PF6/AF3 */

  /* USER CODE BEGIN 2 */
  App_Init();                                  /* 默认常亮，CCR1 = 800 */
  HAL_TIM_Base_Start_IT(&htim6);               /* 启动 1 ms 节拍中断 */
  HAL_TIM_PWM_Start(&htim10, TIM_CHANNEL_1);   /* 启动 PWM 输出 */
  /* USER CODE END 2 */

  while (1)
  {
    /* USER CODE BEGIN 3 */
    App_Run();                /* 非阻塞：采样、消抖、切模式、更新 CCR1 */
    /* USER CODE END 3 */
  }
}

/**
  * @brief System Clock Configuration：HSI 16 MHz -> 168 MHz
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  RCC_OscInitStruct.OscillatorType      = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState            = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState        = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource       = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM            = 8U;
  RCC_OscInitStruct.PLL.PLLN            = 168U;
  RCC_OscInitStruct.PLL.PLLP            = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ            = 7U;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                              | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/**
  * @brief TIM6 更新中断：只推进 1 ms 应用时间
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM6)
  {
    App_Tick1ms();
  }
}

/**
  * @brief EXTI 回调：只记录候选事件，消抖留给主循环
  * @note  HAL_GPIO_EXTI_IRQHandler() 内部已清 EXTI->PR，这里不需要再清
  */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == KEY_PIN)
  {
    App_NotifyKeyEdge();
  }
}

/* USER CODE END 4 */

void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
  }
}
