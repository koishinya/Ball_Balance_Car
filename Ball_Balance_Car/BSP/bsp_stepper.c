/**
 * ============================================================
 *  bsp_stepper.c - 步进电机开环脉冲驱动实现
 *
 *  脉冲产生: TIMA1 PWM (PWM_STEP), 每个PWM周期=1细分步
 *    影子装载+ZERO中断: 变频无毛刺, ZERO中断里数脉冲/应用变频
 *  方向: DIR GPIO (PB9)
 *  使能: EN  GPIO (PB16)
 *
 *  两种模式:
 *    [定步数] Stepper_MoveSteps(steps, rate) → 发 |steps| 个脉冲自动停
 *    [连续]   Stepper_SetSpeed(rate)         → 持续发脉冲, 供闭环用
 *
 *  停止采用 TIMER.md "PWM silence" 模式:
 *    stopCounter + clearPins(ST拉低), 防止ST悬高误触发
 * ============================================================
 */

#include "bsp_stepper.h"
#include "ti_msp_dl_config.h"

/* ============================================================
 *  硬件映射 (来自 SysConfig 生成宏)
 * ============================================================ */
#define STEP_TIMER          PWM_STEP_INST               /* TIMA1 */
#define STEP_CH0            DL_TIMER_CC_0_INDEX
#define STEP_PIN_PORT       GPIO_PWM_STEP_C0_PORT       /* GPIOA */
#define STEP_PIN_ST         GPIO_PWM_STEP_C0_PIN        /* PA28 */
#define STEP_TIMER_CLK      PWM_STEP_INST_CLK_FREQ      /* 1.25MHz */

/* ============================================================
 *  内部状态 (volatile: 中断与应用共享)
 * ============================================================ */
static volatile int32_t  g_steps_remaining = 0;   /* 定步数模式剩余步数 */
static volatile int32_t  g_steps_sent      = 0;   /* 已发脉冲总数 */
static volatile bool     g_limited_mode    = false; /* true=定步数, false=连续 */
static volatile bool     g_running         = false;
static volatile uint32_t g_pending_load    = 0;   /* ZERO中断里待应用的LOAD */
static volatile uint16_t g_pending_cc      = 0;   /* ZERO中断里待应用的CC */

/* ============================================================
 *  rate(脉冲/秒) → 定时器 (LOAD, CC)
 *
 *  LOAD = 定时时钟 / rate, 16位限幅 2~65535
 *  CC   = LOAD/2 → 50%占空比 (ST上升沿=一步)
 * ============================================================ */
static bool RateToLoad(uint32_t rate, uint32_t *load, uint16_t *cc)
{
    if (rate == 0) return false;

    uint32_t l = STEP_TIMER_CLK / rate;
    if (l < 2)     l = 2;
    if (l > 0xFFFF) l = 0xFFFF;

    *load = l;
    *cc   = (uint16_t)(l >> 1);
    if (*cc == 0) *cc = 1;
    return true;
}

/* ============================================================
 *  定时器停止时直接写 LOAD/CC (计数器未运行, 安全)
 * ============================================================ */
static void ApplyStepRate(uint32_t rate)
{
    uint32_t load;
    uint16_t cc;
    if (!RateToLoad(rate, &load, &cc)) return;

    DL_Timer_setLoadValue(STEP_TIMER, load);
    DL_Timer_setCaptureCompareValue(STEP_TIMER, cc, STEP_CH0);
}

/* ============================================================
 *  方向引脚设置 (结合 STEPPER_DIR_FORWARD_LEVEL)
 * ============================================================ */
static void SetDirPin(bool forward)
{
    bool high = (forward == (STEPPER_DIR_FORWARD_LEVEL != 0));
    if (high)
        DL_GPIO_setPins(GPIO_STEP_CTRL_PORT, GPIO_STEP_CTRL_DIR_PIN);
    else
        DL_GPIO_clearPins(GPIO_STEP_CTRL_PORT, GPIO_STEP_CTRL_DIR_PIN);
}

/* ============================================================
 *  停止 PWM 并拉低 ST (PWM silence 模式)
 * ============================================================ */
static void StopPulses(void)
{
    DL_Timer_stopCounter(STEP_TIMER);
    DL_GPIO_clearPins(STEP_PIN_PORT, STEP_PIN_ST);
    g_running        = false;
    g_limited_mode   = false;
    g_pending_load   = 0;
    g_pending_cc     = 0;
}

/* ============================================================
 *  初始化
 * ============================================================ */
void Stepper_Init(void)
{
    /* EN释放(低), DIR默认低, ST拉低, PWM停止 */
    DL_GPIO_clearPins(GPIO_STEP_CTRL_PORT, GPIO_STEP_CTRL_EN_PIN);
    DL_GPIO_clearPins(GPIO_STEP_CTRL_PORT, GPIO_STEP_CTRL_DIR_PIN);
    DL_GPIO_clearPins(STEP_PIN_PORT, STEP_PIN_ST);

    g_steps_remaining = 0;
    g_steps_sent      = 0;
    g_limited_mode    = false;
    g_running         = false;
    g_pending_load    = 0;
    g_pending_cc      = 0;

    /* PWM初始周期 1kHz (不启动, 等命令) */
    DL_Timer_setLoadValue(STEP_TIMER, STEP_TIMER_CLK / 1000);
    DL_Timer_setCaptureCompareValue(STEP_TIMER,
        (STEP_TIMER_CLK / 1000) >> 1, STEP_CH0);
}

/* ============================================================
 *  使能控制
 * ============================================================ */
void Stepper_Enable(bool en)
{
    if (en)
        DL_GPIO_setPins(GPIO_STEP_CTRL_PORT, GPIO_STEP_CTRL_EN_PIN);
    else
        DL_GPIO_clearPins(GPIO_STEP_CTRL_PORT, GPIO_STEP_CTRL_EN_PIN);
}

/* ============================================================
 *  设置方向
 * ============================================================ */
void Stepper_SetDir(bool forward)
{
    SetDirPin(forward);
}

/* ============================================================
 *  开环定步数运动
 * ============================================================ */
void Stepper_MoveSteps(int32_t steps, uint32_t rate)
{
    if (steps == 0) return;

    /* 限幅步频 */
    if (rate < STEPPER_RATE_MIN) rate = STEPPER_RATE_MIN;
    if (rate > STEPPER_RATE_MAX) rate = STEPPER_RATE_MAX;

    /* 先停掉当前运动, 保证起始ST为低 */
    StopPulses();

    /* 方向 */
    SetDirPin(steps > 0);

    /* 配置周期 (计数器未运行, 直接写) */
    ApplyStepRate(rate);

    /* 模式与计数 */
    g_steps_remaining = (steps > 0) ? steps : -steps;
    g_limited_mode    = true;
    g_running         = true;

    /* 使能 + 启动脉冲 */
    Stepper_Enable(true);
    DL_Timer_startCounter(STEP_TIMER);
}

/* ============================================================
 *  连续速度控制 (闭环用)
 * ============================================================ */
void Stepper_SetSpeed(int32_t rate)
{
    /* 限幅 */
    uint32_t a = (rate > 0) ? (uint32_t)rate : (uint32_t)(-rate);
    if (a < STEPPER_RATE_MIN) a = STEPPER_RATE_MIN;
    if (a > STEPPER_RATE_MAX) a = STEPPER_RATE_MAX;

    if (rate == 0)
    {
        StopPulses();
        return;
    }

    /* 方向 */
    SetDirPin(rate > 0);

    if (!g_running)
    {
        /* 首次启动: 直接配置 + 启动 */
        ApplyStepRate(a);
        g_limited_mode  = false;
        g_running       = true;
        Stepper_Enable(true);
        DL_Timer_startCounter(STEP_TIMER);
    }
    else
    {
        /* 运行中变频: 放入 pending, ZERO中断里无毛刺应用 */
        uint32_t load;
        uint16_t cc;
        if (RateToLoad(a, &load, &cc))
        {
            g_pending_load = load;
            g_pending_cc   = cc;
        }
    }
}

/* ============================================================
 *  停止
 * ============================================================ */
void Stepper_Stop(void)
{
    StopPulses();
}

/* ============================================================
 *  状态查询
 * ============================================================ */
bool Stepper_IsRunning(void)
{
    return g_running;
}

int32_t Stepper_GetSentCount(void)
{
    int32_t n;
    __disable_irq();
    n = g_steps_sent;
    __enable_irq();
    return n;
}

int32_t Stepper_GetRemaining(void)
{
    int32_t n;
    __disable_irq();
    n = g_steps_remaining;
    __enable_irq();
    return n;
}

/* ============================================================
 *  TIMA1 中断 - 步进脉冲 ZERO 事件
 *
 *  每个 ZERO = 1 个上升沿 = 1 细分步
 *  定步数模式: 数到 n 自动停; 连续模式: 应用 pending 变频
 * ============================================================ */
void TIMA1_IRQHandler(void)
{
    switch (DL_TimerA_getPendingInterrupt(STEP_TIMER))
    {
    case DL_TIMERA_IIDX_ZERO:
        if (g_limited_mode)
        {
            g_steps_remaining--;
            g_steps_sent++;

            if (g_steps_remaining <= 0)
            {
                /* 到达指定步数 → 停 */
                StopPulses();
                break;
            }
        }
        else
        {
            g_steps_sent++;
        }

        /* 应用待变频 (连续模式) */
        if (g_pending_load != 0)
        {
            DL_Timer_setLoadValue(STEP_TIMER, g_pending_load);
            DL_Timer_setCaptureCompareValue(STEP_TIMER,
                                            g_pending_cc, STEP_CH0);
            g_pending_load = 0;
            g_pending_cc   = 0;
        }
        break;

    default:
        break;
    }
}
