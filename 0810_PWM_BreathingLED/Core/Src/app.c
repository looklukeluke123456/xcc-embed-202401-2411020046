/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : app.c
  * @brief          : 三种灯效 + 按键消抖（全部在主循环里跑，不阻塞）
  ******************************************************************************
  * 分工：
  *   EXTI0 回调        -> App_NotifyKeyEdge()：只置一个候选事件标志
  *   TIM6 1 ms 回调    -> App_Tick1ms()：应用时间计数 +1
  *   主循环            -> App_Run()：1 ms 采样、消抖、切模式、按时间更新 CCR1
  *   TIM10 硬件        -> 按 CCR1 持续输出 PWM，CPU 不参与
  ******************************************************************************
  */
/* USER CODE END Header */

#include "app.h"
#include "gpio.h"
#include "tim.h"

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define MODE_STEADY   0U
#define MODE_BLINK    1U
#define MODE_BREATH   2U

#define KEY_IDLE      0U   /* 等下降沿候选事件 */
#define KEY_PRESS     1U   /* 正在确认按下 */
#define KEY_RELEASE   2U   /* 等松开，防止按住重复切换 */
/* USER CODE END PD */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */
static volatile uint32_t s_ms;          /* 1 ms 应用节拍 */
static volatile uint8_t  s_key_edge;    /* EXTI 记录的候选事件 */

static uint32_t s_last_ms;              /* 主循环上次处理到的节拍 */
static uint8_t  s_mode;
static uint16_t s_ccr;

static uint32_t s_effect_tick;          /* 闪烁 / 呼吸的计时基准 */
static uint8_t  s_blink_on;
static int16_t  s_breath_level;
static int8_t   s_breath_dir;

static uint8_t  s_key_state;
static uint16_t s_key_cnt;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN PFP */
static void App_Apply(uint16_t ccr);
static void App_NextMode(void);
static void App_KeyTask(uint8_t key_low);
static void App_EffectTask(uint32_t now);
static uint8_t App_TakeEdge(void);
/* USER CODE END PFP */

/* Exported functions --------------------------------------------------------*/

void App_Init(void)
{
  s_ms          = 0U;
  s_key_edge    = 0U;
  s_last_ms     = 0U;
  s_mode        = MODE_STEADY;      /* 上电默认常亮 */
  s_ccr         = 0U;               /* 先置 0，保证下面的 App_Apply 真写一次 */
  s_effect_tick = 0U;
  s_blink_on    = 1U;
  s_breath_level = 0;
  s_breath_dir  = 1;
  s_key_state   = KEY_IDLE;
  s_key_cnt     = 0U;

  App_Apply(s_ccr);
}

/**
  * @brief TIM6 更新中断里调用：应用节拍 +1
  */
void App_Tick1ms(void)
{
  s_ms++;
}

/**
  * @brief EXTI 回调里调用：只记录“有候选事件”，不做消抖
  * @note  单字节写，天然原子；但“取走并清零”是多步操作，见 App_TakeEdge()
  */
void App_NotifyKeyEdge(void)
{
  s_key_edge = 1U;
}

/**
  * @brief 主循环任务：每 1 ms 处理一次，永不阻塞
  */
void App_Run(void)
{
  uint32_t now = s_ms;

  if (now == s_last_ms)
  {
    return;                          /* 还没到新的 1 ms */
  }
  s_last_ms = now;

  App_KeyTask((HAL_GPIO_ReadPin(KEY_PORT, KEY_PIN) == GPIO_PIN_RESET) ? 1U : 0U);

#if (DEMO_FIXED_DUTY != 0)
  {
    /* 固定占空比测试：停用三种灯效，只在 0/200/400/800 之间切换 */
    static const uint16_t k_demo[] = { 0U, 200U, 400U, CCR_MAX };
    static uint32_t demo_tick = 0U;
    static uint8_t  demo_idx  = 0U;

#if (DEMO_AUTO_STEP != 0)
    if ((now - demo_tick) >= 2000U)
    {
      demo_tick = now;
      demo_idx  = (uint8_t)((demo_idx + 1U) % 4U);
      App_Apply(k_demo[demo_idx]);
    }
    (void)DEMO_FIXED_CCR;
#else
    (void)demo_tick;
    (void)demo_idx;
    (void)k_demo;
    App_Apply((uint16_t)DEMO_FIXED_CCR);
#endif
  }
#else
  App_EffectTask(now);
#endif
}

/* Private functions --------------------------------------------------------*/

/**
  * @brief 安全地取走候选事件（短临界区，避免读-清之间丢事件）
  */
static uint8_t App_TakeEdge(void)
{
  uint8_t e;

  __disable_irq();
  e = s_key_edge;
  s_key_edge = 0U;
  __enable_irq();

  return e;
}

/**
  * @brief 按键状态机：候选事件 -> 20 ms 低确认按下 -> 20 ms 高确认松开
  */
static void App_KeyTask(uint8_t key_low)
{
  switch (s_key_state)
  {
    case KEY_IDLE:
      if (App_TakeEdge() != 0U)
      {
        s_key_state = KEY_PRESS;
        s_key_cnt   = (key_low != 0U) ? 1U : 0U;
      }
      break;

    case KEY_PRESS:
      if (key_low != 0U)
      {
        s_key_cnt++;
        if (s_key_cnt >= KEY_DEBOUNCE_MS)
        {
          App_NextMode();
          s_key_state = KEY_RELEASE;
          s_key_cnt   = 0U;
        }
      }
      else
      {
        s_key_cnt = 0U;                /* 抖动/误触发，重新采样 */
      }
      break;

    case KEY_RELEASE:
      if (key_low == 0U)
      {
        s_key_cnt++;
        if (s_key_cnt >= KEY_DEBOUNCE_MS)
        {
          (void)App_TakeEdge();        /* 丢掉按住期间残留的事件 */
          s_key_state = KEY_IDLE;
          s_key_cnt   = 0U;
        }
      }
      else
      {
        s_key_cnt = 0U;                /* 还在按住 */
      }
      break;

    default:
      s_key_state = KEY_IDLE;
      break;
  }
}

/**
  * @brief 三种灯效，按 1 ms 节拍推进
  */
static void App_EffectTask(uint32_t now)
{
  switch (s_mode)
  {
    case MODE_STEADY:
      App_Apply((uint16_t)CCR_MAX);
      break;

    case MODE_BLINK:
      if ((now - s_effect_tick) >= BLINK_INTERVAL_MS)
      {
        s_effect_tick = now;
        s_blink_on = (s_blink_on != 0U) ? 0U : 1U;
      }
      App_Apply((s_blink_on != 0U) ? (uint16_t)CCR_MAX : 0U);
      break;

    case MODE_BREATH:
      if ((now - s_effect_tick) >= BREATH_INTERVAL_MS)
      {
        int16_t next;

        s_effect_tick = now;
        next = (int16_t)(s_breath_level + (int16_t)(BREATH_STEP * s_breath_dir));

        if (next >= (int16_t)CCR_MAX)
        {
          next = (int16_t)CCR_MAX;
          s_breath_dir = -1;           /* 到顶，转暗 */
        }
        else if (next <= 0)
        {
          next = 0;
          s_breath_dir = 1;            /* 到底，转亮 */
        }

        s_breath_level = next;
        App_Apply((uint16_t)s_breath_level);
      }
      break;

    default:
      s_mode = MODE_STEADY;
      break;
  }
}

/**
  * @brief 切到下一个模式，并重置亮度 / 方向 / 计时基准
  */
static void App_NextMode(void)
{
  s_mode = (uint8_t)((s_mode + 1U) % 3U);
  s_effect_tick = s_ms;

  switch (s_mode)
  {
    case MODE_STEADY:
      s_ccr = (uint16_t)CCR_MAX;
      App_Apply(s_ccr);
      break;

    case MODE_BLINK:
      s_blink_on = 1U;
      s_ccr = (uint16_t)CCR_MAX;
      App_Apply(s_ccr);
      break;

    case MODE_BREATH:
      s_breath_level = 0;
      s_breath_dir   = 1;
      s_ccr = 0U;
      App_Apply(s_ccr);
      break;

    default:
      break;
  }
}

/**
  * @brief 写 CCR1（避免重复写同一个值）
  */
static void App_Apply(uint16_t ccr)
{
  if (ccr == s_ccr)
  {
    return;
  }

  s_ccr = ccr;
  __HAL_TIM_SET_COMPARE(&htim10, TIM_CHANNEL_1, ccr);
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */
