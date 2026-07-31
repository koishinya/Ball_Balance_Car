/**
 * ============================================================
 *  bsp_encoder.c - MS42CG 编码器读取实现
 *
 *  AB:  GPIO双边沿中断 + 软件查表正交解码 (4096计数/圈)
 *  PWM: TIMG6 输入捕获 (Combined模式) 测占空比 → 单圈绝对角度
 *  Z :  GPIO中断, 每圈+1
 *
 *  捕获逻辑参照 SDK 例程 timx_timer_mode_capture_duty_and_period:
 *    - CC1_DN 中断里读 CC1 得到捕获计数, 手动重载规避 errata TIMER_ERR_01
 *    - ZERO 中断里失去信号则重新同步
 * ============================================================
 */

#include "bsp_encoder.h"
#include "ti_msp_dl_config.h"

/* ============================================================
 *  硬件映射 (来自 SysConfig 生成宏)
 * ============================================================ */
#define ENC_AB_PORT     GPIO_ENC_AB_PORT          /* GPIOA */
#define ENC_A_PIN       GPIO_ENC_AB_PHASE_A_PIN   /* PA13 */
#define ENC_B_PIN       GPIO_ENC_AB_PHASE_B_PIN   /* PA31 */
#define ENC_Z_PORT      GPIO_ENC_Z_PORT           /* GPIOB */
#define ENC_Z_PIN       GPIO_ENC_Z_PHASE_Z_PIN    /* PB15 */
#define CAPTURE_TIMER   CAPTURE_ENC_INST          /* TIMG6 */

/* ============================================================
 *  内部状态 (volatile: 中断与应用共享)
 * ============================================================ */
static volatile int32_t  g_enc_abs     = 0;   /* AB绝对计数 */
static volatile uint32_t g_z_count     = 0;   /* Z圈数 */
static volatile int32_t  g_zero_ref    = 0;   /* 零点对应的AB计数 */

static uint8_t s_last_ab = 0;                /* AB上一次状态 (查表法) */

/* PWM捕获状态 */
static uint32_t g_load_value  = 0;
static volatile bool    g_synced      = false;
static volatile uint32_t g_capture_cnt = 0;
static volatile bool    g_angle_ready = false;

static float g_angle_offset = 0.0f;          /* 角度基准 (上电PWM绝对角) */

/* ============================================================
 *  正交解码查表 (标准4x)
 *
 *  将AB相编码为2bit: (A<<1)|B, 即 0~3
 *  table[prev*4 + curr] 给出方向: +1正转, -1反转, 0非法
 *  合法正转: 0→1→3→2→0...  合法反转: 0→2→3→1→0...
 * ============================================================ */
static int8_t Quadrature_Decode(uint8_t prev, uint8_t curr)
{
    static const int8_t table[16] = {
         0,  1, -1,  0,   /* prev=0 */
        -1,  0,  0,  1,   /* prev=1 */
         1,  0,  0, -1,   /* prev=2 */
         0, -1,  1,  0    /* prev=3 */
    };
    return table[(prev << 2) | curr];
}

/* ============================================================
 *  AB正交解码 (在GPIOA中断中调用)
 * ============================================================ */
void Encoder_AB_Decode(void)
{
    uint8_t a = (DL_GPIO_readPins(ENC_AB_PORT, ENC_A_PIN) != 0) ? 1 : 0;
    uint8_t b = (DL_GPIO_readPins(ENC_AB_PORT, ENC_B_PIN) != 0) ? 1 : 0;

    uint8_t curr = (a << 1) | b;
    int8_t  dir  = Quadrature_Decode(s_last_ab, curr);

    if (dir != 0)
    {
        /* 有效跳变才更新状态 */
        s_last_ab = curr;
        g_enc_abs += dir;
    }
}

/* ============================================================
 *  Z零点脉冲 (在GPIOB中断中调用)
 * ============================================================ */
void Encoder_Z_Update(void)
{
    g_z_count++;
}

/* ============================================================
 *  PWM 单圈绝对角度 (占空比 0~100% → 0~360°)
 * ============================================================ */
float Encoder_GetPwmAbsAngleDeg(void)
{
    if (!g_angle_ready) return 0.0f;

    /* CC0 = 上升沿捕获值, g_capture_cnt = 下降沿(CC1)捕获值 */
    uint32_t cc0    = DL_TimerG_getCaptureCompareValue(CAPTURE_TIMER,
                                                       DL_TIMER_CC_0_INDEX);
    uint32_t period = g_load_value - g_capture_cnt;
    if (period == 0) return 0.0f;

    /* 占空比(‰的百分比) → 角度 = 占空比% × 3.6 */
    uint32_t duty_x100 = ((g_load_value - cc0) * 100u) / period;
    return (float)duty_x100 * 3.6f;
}

/* ============================================================
 *  初始化 (需在使能中断后调用, 捕获ISR需运行以完成同步)
 * ============================================================ */
void Encoder_Init(void)
{
    g_enc_abs  = 0;
    g_z_count  = 0;
    g_zero_ref = 0;

    /* 读取初始AB电平 (查表法需要上一次状态) */
    uint8_t a = (DL_GPIO_readPins(ENC_AB_PORT, ENC_A_PIN) != 0) ? 1 : 0;
    uint8_t b = (DL_GPIO_readPins(ENC_AB_PORT, ENC_B_PIN) != 0) ? 1 : 0;
    s_last_ab = (a << 1) | b;

    /* PWM捕获初始化 (参照SDK例程) */
    g_load_value  = DL_TimerG_getLoadValue(CAPTURE_TIMER);
    g_synced      = false;
    g_angle_ready = false;
    DL_TimerG_setCoreHaltBehavior(CAPTURE_TIMER, DL_TIMER_CORE_HALT_IMMEDIATE);
    DL_TimerG_startCounter(CAPTURE_TIMER);

    /* 等待捕获同步 (最多~10ms), 读取PWM绝对角作为角度基准 */
    uint32_t wait = 10;
    while (wait-- && !g_angle_ready)
    {
        delay_cycles(80000);   /* ~1ms @ 80MHz */
    }
    g_angle_offset = Encoder_GetPwmAbsAngleDeg();
}

/* ============================================================
 *  查询接口
 * ============================================================ */
int32_t Encoder_GetCount(void)
{
    int32_t n;
    __disable_irq();
    n = g_enc_abs;
    __enable_irq();
    return n;
}

uint32_t Encoder_GetZCount(void)
{
    uint32_t n;
    __disable_irq();
    n = g_z_count;
    __enable_irq();
    return n;
}

float Encoder_GetAngleDeg(void)
{
    return g_angle_offset +
        (float)((g_enc_abs - g_zero_ref) * ENCODER_SIGN) * ENCODER_DEG_PER_COUNT;
}

void Encoder_SetZero(void)
{
    __disable_irq();
    g_zero_ref     = g_enc_abs;
    g_angle_offset = 0.0f;
    __enable_irq();
}

/* ============================================================
 *  GROUP1 中断 - 编码器 GPIO (GPIOA=A/B, GPIOB=Z)
 *  MSPM0G3507 将 GPIOA/GPIOB 合并在 GROUP1 中断
 * ============================================================ */
void GROUP1_IRQHandler(void)
{
    /* GPIOA: 编码器 A/B */
    uint32_t pa = DL_GPIO_getEnabledInterruptStatus(GPIOA, ENC_A_PIN | ENC_B_PIN);
    if (pa)
    {
        DL_GPIO_clearInterruptStatus(GPIOA, pa);
        Encoder_AB_Decode();
    }

    /* GPIOB: 编码器 Z */
    uint32_t pb = DL_GPIO_getEnabledInterruptStatus(GPIOB, ENC_Z_PIN);
    if (pb)
    {
        DL_GPIO_clearInterruptStatus(GPIOB, pb);
        Encoder_Z_Update();
    }
}

/* ============================================================
 *  TIMG6 中断 - 编码器PWM捕获 (CC1_DN + ZERO)
 * ============================================================ */
void TIMG6_IRQHandler(void)
{
    switch (DL_TimerG_getPendingInterrupt(CAPTURE_TIMER))
    {
    case DL_TIMERG_IIDX_CC1_DN:
        if (g_synced)
        {
            g_capture_cnt = DL_TimerG_getCaptureCompareValue(CAPTURE_TIMER,
                                                             DL_TIMER_CC_1_INDEX);
            g_angle_ready = true;
        }
        else
        {
            g_synced = true;
        }
        /* errata TIMER_ERR_01: 手动重载规避捕获限制 */
        DL_TimerG_setTimerCount(CAPTURE_TIMER, g_load_value);
        break;

    case DL_TIMERG_IIDX_ZERO:
        /* 计数器到0 → 无信号或丢失, 需重新同步 */
        g_synced = false;
        break;

    default:
        break;
    }
}
