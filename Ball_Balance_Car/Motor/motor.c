/**
 * ============================================================
 *  motor.c - 电机驱动模块实现
 *  硬件: MSPM0G3507 + AT8236 × 2 + HG310霍尔编码器(500PPR)
 *  
 *  ★★★ AT8236 双PWM控制 (不需要方向GPIO) ★★★
 *  正转: IN1=PWM, IN2=0
 *  反转: IN1=0, IN2=PWM
 *  刹车: IN1=1, IN2=1
 *  滑行: IN1=0, IN2=0
 *  
 *  ★★★ 编码器: 两个独立GPIO中断组 ★★★
 *  左编码器(PB19+PB18) → GPIOB_INT_IRQn
 *  右编码器(PA24+PA17) → GPIOA_INT_IRQn
 *  
 *  ★★★ PWM: TIMA0 4通道 ★★★
 *  CH0(PA8)=左IN1, CH1(PA22)=左IN2
 *  CH2(PA15)=右IN1, CH3(PA12)=右IN2
 * ============================================================
 */

#include "motor.h"
#include "ti_msp_dl_config.h"

/* ============================================================
 *  局部变量
 * ============================================================ */

/* ---- 编码器周期计数器 (每次读取后清零) ---- */
static volatile int32_t g_enc_left_period  = 0;
static volatile int32_t g_enc_right_period = 0;

/* ---- 编码器绝对计数器 (累计不清零, 里程计用) ---- */
static volatile int32_t g_enc_left_abs  = 0;
static volatile int32_t g_enc_right_abs = 0;

/* ---- 上一次AB状态 (查表法解码用) ---- */
static uint8_t s_last_ab_left  = 0;
static uint8_t s_last_ab_right = 0;

/* ---- 编码器读取模式 ---- */
static encoder_mode_t g_enc_mode = ENC_MODE_PERIODIC;

/* ============================================================
 *  PWM定时器宏 (从ti_msp_dl_config.h映射)
 * ============================================================ */
#define PWM_TIMER               PWM_MOTOR_INST      /* TIMA0 */
#define PWM_CH_LEFT_IN1         DL_TIMER_CC_0_INDEX /* PA8  */
#define PWM_CH_LEFT_IN2         DL_TIMER_CC_1_INDEX /* PA22 */
#define PWM_CH_RIGHT_IN1        DL_TIMER_CC_2_INDEX /* PA15 */
#define PWM_CH_RIGHT_IN2        DL_TIMER_CC_3_INDEX /* PA12 */

/* ============================================================
 *  编码器解码查表
 *  
 *  将AB相编码为2bit: (A<<1)|B, 即 0~3
 *  table[prev*4 + curr] 给出方向: +1正转, -1反转, 0非法
 *  
 *  合法正转: 0→1→3→2→0...
 *  合法反转: 0→2→3→1→0...
 * ============================================================ */
static int8_t Quadrature_Decode(uint8_t prev, uint8_t curr)
{
    static const int8_t table[16] = {
         0,  1, -1,  0,   // prev=0
        -1,  0,  0,  1,   // prev=1
         1,  0,  0, -1,   // prev=2
         0, -1,  1,  0    // prev=3
    };
    return table[(prev << 2) | curr];
}

/* ============================================================
 *  读取单路编码器的AB电平并解码
 * ============================================================ */
static int8_t ReadAndDecode(GPIO_Regs *port_a, uint32_t pin_a,
                            GPIO_Regs *port_b, uint32_t pin_b,
                            uint8_t *last_state)
{
    /* 读A相电平 */
    uint8_t a = (DL_GPIO_readPins(port_a, pin_a) != 0) ? 1 : 0;
    /* 读B相电平 */
    uint8_t b = (DL_GPIO_readPins(port_b, pin_b) != 0) ? 1 : 0;

    uint8_t curr = (a << 1) | b;   // 当前AB状态: 0~3
    int8_t  dir  = Quadrature_Decode(*last_state, curr);

    if (dir != 0)
    {
        /* 有效跳变才更新状态 */
        *last_state = curr;
    }

    return dir;
}

/* ============================================================
 *  左编码器解码 (在GPIOB中断中调用)
 * ============================================================ */
void Encoder_Left_Decode(void)
{
    int8_t dir = ReadAndDecode(
        GPIO_ENCODER_LEFT_PORT, GPIO_ENCODER_LEFT_PHASE_AL_PIN,
        GPIO_ENCODER_LEFT_PORT, GPIO_ENCODER_LEFT_PHASE_BL_PIN,
        &s_last_ab_left);

    if (dir != 0)
    {
        g_enc_left_period += dir;
        g_enc_left_abs    += dir;
    }
}

/* ============================================================
 *  右编码器解码 (在GPIOA中断中调用)
 * ============================================================ */
void Encoder_Right_Decode(void)
{
    int8_t dir = ReadAndDecode(
        GPIO_ENCODER_RIGHT_PORT, GPIO_ENCODER_RIGHT_PHASE_AR_PIN,
        GPIO_ENCODER_RIGHT_PORT, GPIO_ENCODER_RIGHT_PHASE_BR_PIN,
        &s_last_ab_right);

    if (dir != 0)
    {
        g_enc_right_period += dir;
        g_enc_right_abs    += dir;
    }
}

/* ============================================================
 *  GPIOA中断服务函数 (右编码器: PA24/PA17)
 * ============================================================ */
void GPIOA_IRQHandler(void)
{
    uint32_t pins = GPIO_ENCODER_RIGHT_PHASE_AR_PIN | GPIO_ENCODER_RIGHT_PHASE_BR_PIN;
    uint32_t pending = DL_GPIO_getEnabledInterruptStatus(GPIOA, pins);

    if (pending)
    {
        DL_GPIO_clearInterruptStatus(GPIOA, pending);
        Encoder_Right_Decode();
    }
}

/* ============================================================
 *  GPIOB中断服务函数 (左编码器: PB19/PB18)
 * ============================================================ */
void GPIOB_IRQHandler(void)
{
    uint32_t pins = GPIO_ENCODER_LEFT_PHASE_AL_PIN | GPIO_ENCODER_LEFT_PHASE_BL_PIN;
    uint32_t pending = DL_GPIO_getEnabledInterruptStatus(GPIOB, pins);

    if (pending)
    {
        DL_GPIO_clearInterruptStatus(GPIOB, pending);
        Encoder_Left_Decode();
    }
}

/* ============================================================
 *  编码器初始化
 * ============================================================ */
void Encoder_Init(void)
{
    /* 清零计数器 */
    g_enc_left_period  = 0;
    g_enc_right_period = 0;
    g_enc_left_abs     = 0;
    g_enc_right_abs    = 0;

    /* 读取初始AB电平 */
    uint8_t aL = (DL_GPIO_readPins(GPIO_ENCODER_LEFT_PORT,
                   GPIO_ENCODER_LEFT_PHASE_AL_PIN) != 0) ? 1 : 0;
    uint8_t bL = (DL_GPIO_readPins(GPIO_ENCODER_LEFT_PORT,
                   GPIO_ENCODER_LEFT_PHASE_BL_PIN) != 0) ? 1 : 0;
    s_last_ab_left = (aL << 1) | bL;

    uint8_t aR = (DL_GPIO_readPins(GPIO_ENCODER_RIGHT_PORT,
                   GPIO_ENCODER_RIGHT_PHASE_AR_PIN) != 0) ? 1 : 0;
    uint8_t bR = (DL_GPIO_readPins(GPIO_ENCODER_RIGHT_PORT,
                   GPIO_ENCODER_RIGHT_PHASE_BR_PIN) != 0) ? 1 : 0;
    s_last_ab_right = (aR << 1) | bR;

    g_enc_mode = ENC_MODE_PERIODIC;
}

/* ============================================================
 *  设置单路PWM占空比
 * ============================================================ */
static void SetPWM(uint32_t ch, uint16_t value)
{
    if (value > PWM_PERIOD) value = PWM_PERIOD;
    DL_Timer_setCaptureCompareValue(PWM_TIMER, value, ch);
}

/* ============================================================
 *  AT8236 单电机控制 (双PWM模式)
 *
 *  speed > 0  → 正转: IN1=PWM, IN2=0
 *  speed < 0  → 反转: IN1=0, IN2=PWM
 *  speed = 0  → 刹车: IN1=1, IN2=1
 * ============================================================ */
static void SetSingleMotorAT8236(int16_t speed,
                                 uint32_t ch_in1, uint32_t ch_in2)
{
    if (speed > 0)
    {
        /* 正转: IN1=PWM, IN2=0
         * PWM输出: CC值越小→占空比越大(一直HIGH)
         * AT8236: IN1=PWM占空比, IN2=LOW */
        SetPWM(ch_in1, PWM_PERIOD - (uint16_t)speed);
        SetPWM(ch_in2, PWM_PERIOD);               // 0% duty = LOW
    }
    else if (speed < 0)
    {
        /* 反转: IN1=0, IN2=PWM */
        SetPWM(ch_in1, PWM_PERIOD);
        SetPWM(ch_in2, PWM_PERIOD - (uint16_t)(-speed));
    }
    else
    {
        /* 刹车 (IN1=1, IN2=1 = 100%占空比 = 一直HIGH) */
        SetPWM(ch_in1, 0);
        SetPWM(ch_in2, 0);
    }
}

/* ============================================================
 *  电机初始化
 * ============================================================ */
void Motor_Init(void)
{
    /* PWM由SysConfig初始化, 这里只需初始刹车 */
    Motor_Brake();
}

/* ============================================================
 *  设置左右电机速度
 *  
 *  left_speed  >0 左轮正转, <0 反转, =0 刹车
 *  right_speed >0 右轮正转, <0 反转, =0 刹车
 * ============================================================ */
void Motor_SetSpeed(int16_t left_speed, int16_t right_speed)
{
    /* 限幅 */
    if (left_speed  >  PWM_PERIOD) left_speed  =  PWM_PERIOD;
    if (left_speed  < -PWM_PERIOD) left_speed  = -PWM_PERIOD;
    if (right_speed >  PWM_PERIOD) right_speed =  PWM_PERIOD;
    if (right_speed < -PWM_PERIOD) right_speed = -PWM_PERIOD;

    /* 左电机: CH0=IN1, CH1=IN2 */
    SetSingleMotorAT8236(left_speed, PWM_CH_LEFT_IN1, PWM_CH_LEFT_IN2);

    /* 右电机: CH2=IN1, CH3=IN2 */
    SetSingleMotorAT8236(right_speed, PWM_CH_RIGHT_IN1, PWM_CH_RIGHT_IN2);
}

/* ============================================================
 *  电机刹车 (IN1=1, IN2=1)
 * ============================================================ */
void Motor_Brake(void)
{
    /* 刹车: IN1=1, IN2=1 → CC=0 → 100%占空比 → 一直HIGH */
    SetPWM(PWM_CH_LEFT_IN1,  0);
    SetPWM(PWM_CH_LEFT_IN2,  0);
    SetPWM(PWM_CH_RIGHT_IN1, 0);
    SetPWM(PWM_CH_RIGHT_IN2, 0);
}

/* ============================================================
 *  电机滑行 (IN1=0, IN2=0)
 * ============================================================ */
void Motor_Coast(void)
{
    /* 滑行: IN1=0, IN2=0 → CC=PERIOD → 0%占空比 → 一直LOW */
    SetPWM(PWM_CH_LEFT_IN1,  PWM_PERIOD);
    SetPWM(PWM_CH_LEFT_IN2,  PWM_PERIOD);
    SetPWM(PWM_CH_RIGHT_IN1, PWM_PERIOD);
    SetPWM(PWM_CH_RIGHT_IN2, PWM_PERIOD);
}

/* ============================================================
 *  读取编码器 - 周期模式 (读取后清零)
 * ============================================================ */
int16_t Encoder_GetCountLeft(void)
{
    int32_t cnt;
    __disable_irq();
    cnt = g_enc_left_period;
    g_enc_left_period = 0;
    __enable_irq();
    return (int16_t)cnt;
}

int16_t Encoder_GetCountRight(void)
{
    int32_t cnt;
    __disable_irq();
    cnt = g_enc_right_period;
    g_enc_right_period = 0;
    __enable_irq();
    return (int16_t)cnt;
}

/* ============================================================
 *  读取编码器 - 绝对模式 (不清零)
 * ============================================================ */
int32_t Encoder_GetAbsCountLeft(void)
{
    int32_t cnt;
    __disable_irq();
    cnt = g_enc_left_abs;
    __enable_irq();
    return cnt;
}

int32_t Encoder_GetAbsCountRight(void)
{
    int32_t cnt;
    __disable_irq();
    cnt = g_enc_right_abs;
    __enable_irq();
    return cnt;
}

/* ============================================================
 *  清零编码器
 * ============================================================ */
void Encoder_ResetCountLeft(void)
{
    __disable_irq();
    g_enc_left_period = 0;
    __enable_irq();
}

void Encoder_ResetCountRight(void)
{
    __disable_irq();
    g_enc_right_period = 0;
    __enable_irq();
}

/* ============================================================
 *  设置/获取编码器模式
 * ============================================================ */
void Encoder_SetMode(encoder_mode_t mode)
{
    g_enc_mode = mode;
}

encoder_mode_t Encoder_GetMode(void)
{
    return g_enc_mode;
}

/* ============================================================
 *  里程计
 * ============================================================ */
float Motor_GetDistanceLeft(void)
{
    return (float)Encoder_GetAbsCountLeft() * DISTANCE_PER_COUNT;
}

float Motor_GetDistanceRight(void)
{
    return (float)Encoder_GetAbsCountRight() * DISTANCE_PER_COUNT;
}

void Motor_ResetOdometer(void)
{
    __disable_irq();
    g_enc_left_abs  = 0;
    g_enc_right_abs = 0;
    __enable_irq();
}

void Motor_GetTotalPulses(int32_t *left, int32_t *right)
{
    __disable_irq();
    *left  = g_enc_left_abs;
    *right = g_enc_right_abs;
    __enable_irq();
}
