/**
 * ============================================================
 *  app_main.c - H题 车载平衡滚球运动控制系统 黑线循迹任务
 *  第二小问: 一圈快速循迹停车
 *
 *  功能概述:
 *    1. YB-MUX04 I2C读8路红外传感器
 *    2. 巡线PID + 速度PID串级控制
 *    3. 编码器里程计计程
 *    4. A点5cm线检测停车
 *    5. S2按键启动
 *    6. 计时 + 调试输出
 *
 *  硬件: MSPM0G3507 + AT8236×2 + HG310编码器(500PPR) + YB-MUX04
 *
 *  控制架构 (串级PID):
 *    外环: 巡线PID (20ms) → 输出差分速度
 *    内环: 速度PID (100ms) → 输出PWM
 * ============================================================
 */

#include "app_main.h"
#include "ti_msp_dl_config.h"
#include "../Motor/motor.h"
#include "../Motor/pid.h"
#include "../Tracker/line_sensor.h"
#include "../Tracker/line_follower.h"
#include "../Comm/uart_comm.h"

/* ============================================================
 *  系统节拍变量
 *
 *  TIMG0周期=20ms, g_sys_tick_ms每次中断+20
 *  g_sys_tick_20ms  = 每20ms置位 (巡线控制)
 *  g_sys_tick_100ms = 每100ms置位 (速度PID)
 * ============================================================ */
volatile uint8_t  g_sys_tick_20ms  = 0;
volatile uint8_t  g_sys_tick_100ms = 0;
volatile uint32_t g_sys_tick_ms    = 0;

/* ---- 循迹模式状态 ---- */
volatile lf_state_t   g_lf_state        = LF_IDLE;
volatile uint32_t     g_lap_start_ms    = 0;
volatile uint8_t      g_a_line_count    = 0;
volatile uint8_t      g_lap_count       = 0;
volatile uint8_t      g_a_point_armed   = 1;   // 1=允许检测A点, 0=必须先离开A点再检测

/* ---- 速度PID目标 (由line_follower设置, 速度PID读取) ---- */
volatile int16_t g_target_speed_left  = 0;
volatile int16_t g_target_speed_right = 0;

/* ---- PID控制器实例 ---- */
static pid_ctrl_t g_pid_left;
static pid_ctrl_t g_pid_right;

/* ---- 编码器追踪: 保存上次绝对值, 用于计算20ms增量 ---- */
static int32_t g_last_enc_left  = 0;
static int32_t g_last_enc_right = 0;

/* ============================================================
 *  PID参数 (速度闭环, 内环)
 * ============================================================ */
#define PID_KP              0.8f
#define PID_KI              0.05f
#define PID_KD              0.1f
#define PID_INT_LIMIT       500.0f
#define PID_OUTPUT_LIMIT    2000.0f

/* ============================================================
 *  S2按键参数 (PB21, PULL_UP, 按下=0)
 * ============================================================ */
#define BUTTON_DEBOUNCE_US  30000   // 30ms消抖

/* ============================================================
 *  TIMG0定时器中断 - 20ms系统节拍
 *
 *  SysConfig名称: TIMER_0_INST_IRQHandler → TIMG0_IRQHandler
 *  周期: 20ms
 * ============================================================ */
void TIMG0_IRQHandler(void)
{
    /* 清除中断标志 */
    DL_Timer_clearInterruptStatus(TIMER_0_INST, DL_TIMER_INTERRUPT_ZERO_EVENT);

    /* 每20ms累计毫秒数 */
    g_sys_tick_ms += MS_PER_TICK;

    /* 20ms标志: 巡线控制用 */
    g_sys_tick_20ms = 1;

    /* 每5次中断(100ms): 里程计+调试输出 */
    if ((g_sys_tick_ms % 100) == 0)
    {
        g_sys_tick_100ms = 1;
    }
}

/* ============================================================
 *  PID初始化 (左右两个速度控制器)
 * ============================================================ */
void PID_InitAll(void)
{
    PID_Init(&g_pid_left,  PID_KP, PID_KI, PID_KD,
             PID_INT_LIMIT, PID_OUTPUT_LIMIT);
    PID_Init(&g_pid_right, PID_KP, PID_KI, PID_KD,
             PID_INT_LIMIT, PID_OUTPUT_LIMIT);
}

/* ============================================================
 *  PID速度控制 (每20ms调用, 与巡线PID同频)
 *
 *  用绝对编码器计算20ms增量, ×5换算为100ms单位,
 *  使SPEED_CRUISE等常量和PID参数语义不变。
 * ============================================================ */
void PID_SpeedControl(void)
{
    int32_t abs_left  = Encoder_GetAbsCountLeft();
    int32_t abs_right = Encoder_GetAbsCountRight();

    /* 20ms增量 ×5 = counts/100ms (与SPEED_*目标值单位对齐) */
    int16_t speed_left  = (int16_t)((abs_left  - g_last_enc_left)  * 5);
    int16_t speed_right = (int16_t)((abs_right - g_last_enc_right) * 5);

    g_last_enc_left  = abs_left;
    g_last_enc_right = abs_right;

    int16_t pwm_left  = PID_Compute(&g_pid_left,
                                    (float)g_target_speed_left,
                                    (float)speed_left);
    int16_t pwm_right = PID_Compute(&g_pid_right,
                                    (float)g_target_speed_right,
                                    (float)speed_right);

    Motor_SetSpeed(pwm_left, pwm_right);
}

/* ============================================================
 *  S2按键检测 (PB21, 上拉, 按下=低电平)
 *
 *  带消抖: 检测到低电平后延时再确认
 * ============================================================ */
bool Button_IsS2Pressed(void)
{
    /* 读取S2电平 (PB21) */
    if (DL_GPIO_readPins(GPIO_SWITCH_S2_PORT, GPIO_SWITCH_S2_S2_PIN) == 0)
    {
        /* 检测到低电平, 延时消抖 */
        delay_cycles(BUTTON_DEBOUNCE_US * 80);  // 80MHz ≈ 30ms

        /* 再次确认 */
        if (DL_GPIO_readPins(GPIO_SWITCH_S2_PORT, GPIO_SWITCH_S2_S2_PIN) == 0)
        {
            return true;
        }
    }
    return false;
}

/* ============================================================
 *  LED状态指示
 * ============================================================ */

void LED_SetBlue(void)
{
    DL_GPIO_clearPins(GPIO_LED2_BLUE_PORT,
        GPIO_LED2_BLUE_LED2_BLUE_PIN);
    DL_GPIO_clearPins(GPIO_LED2_RED_PORT,
        GPIO_LED2_RED_LED2_RED_PIN);
    DL_GPIO_clearPins(GPIO_LED2_GREEN_PORT,
        GPIO_LED2_GREEN_LED2_GREEN_PIN);
    DL_GPIO_setPins(GPIO_LED2_BLUE_PORT,
        GPIO_LED2_BLUE_LED2_BLUE_PIN);
}

void LED_SetArrived(void)
{
    DL_GPIO_clearPins(GPIO_LED2_BLUE_PORT,
        GPIO_LED2_BLUE_LED2_BLUE_PIN);
    DL_GPIO_clearPins(GPIO_LED2_GREEN_PORT,
        GPIO_LED2_GREEN_LED2_GREEN_PIN);
    DL_GPIO_setPins(GPIO_LED2_RED_PORT,
        GPIO_LED2_RED_LED2_RED_PIN);
}

void LED_SetHome(void)
{
    DL_GPIO_clearPins(GPIO_LED2_BLUE_PORT,
        GPIO_LED2_BLUE_LED2_BLUE_PIN);
    DL_GPIO_clearPins(GPIO_LED2_RED_PORT,
        GPIO_LED2_RED_LED2_RED_PIN);
    DL_GPIO_setPins(GPIO_LED2_GREEN_PORT,
        GPIO_LED2_GREEN_LED2_GREEN_PIN);
}

/* ============================================================
 *  循迹模式初始化
 * ============================================================ */
void LineFollow_Init(void)
{
    /* 巡线传感器初始化 (UART1) */
    LineSensor_Init();

    /* 巡线PID + 里程计初始化 */
    LineFollower_Init();

    /* 状态机初始化 */
    g_lf_state     = LF_IDLE;
    g_lap_count    = 0;
    g_a_line_count = 0;
    g_lap_start_ms = 0;
    g_a_point_armed = 1;   // 允许出发检测

    /* 目标距离: 一圈 */
    LineFollower_SetTargetDistance(LAP_DISTANCE_MM);

    /* 初始速度 */
    g_target_speed_left  = 0;
    g_target_speed_right = 0;

    /* 初始LED: 绿灯 (等待启动) */
    LED_SetHome();
    DL_GPIO_clearPins(GPIO_LED1_PORT, GPIO_LED1_LED1_PIN);

    UART_Printf_Debug("[LF] Line Follower Ready\r\n");
    UART_Printf_Debug("[LF] Press S2 to start\r\n");
}

/* ============================================================
 *  循迹模式状态机
 *
 *  在20ms和100ms节拍中运行:
 *    20ms: 传感器读取 → 巡线PID → 目标速度
 *    100ms: 里程计更新 → 速度PID → 调试输出
 * ============================================================ */
void LineFollow_StateMachine(void)
{
    /* ---- 20ms任务: 巡线控制 + A点检测 ---- */
    if (+g_sys_tick_20ms)
    {
        g_sys_tick_20ms = 0;

        switch (g_lf_state)
        {
        case LF_IDLE:
            /* 等待S2按键启动 */
            if (Button_IsS2Pressed())
            {
                g_lf_state = LF_START;
                UART_Printf_Debug("[LF] S2 Pressed, Starting...\r\n");

                /* 等待按键释放 */
                while (DL_GPIO_readPins(GPIO_SWITCH_S2_PORT,
                       GPIO_SWITCH_S2_S2_PIN) == 0) { }
            }
            break;

        case LF_START:
            /* 重置里程计 */
            Odometer_Reset();

            /* 重置A点检测状态 */
            g_a_line_count  = 0;
            g_lap_count     = 0;
            g_a_point_armed = 1;   // 允许出发检测

            /* 记录起步时刻 */
            g_lap_start_ms = g_sys_tick_ms;

            /* LED: 蓝灯 (运行中) */
            LED_SetBlue();

            UART_Printf_Debug("[LF] Start! Target distance: %.0fmm\r\n",
                              LineFollower_GetTargetDistance());

            g_lf_state = LF_RUNNING;
            break;

        case LF_RUNNING:
        {
            /* ---- 1. 读取传感器 ---- */
            uint8_t raw = LineSensor_Read();
            if (raw == 0xFF)
            {
                /* I2C超时/失败, 跳过本次控制 */
                break;
            }

            /* ---- 2. 计算线位置 ---- */
            int16_t pos = LineSensor_GetPosition();
            float dist  = Odometer_GetDistanceMM();

            /* ---- 3. 巡线控制 (设目标速度) ---- */
            LineFollower_Control(pos, raw, dist);

            /* ---- 4. A点启停线检测 (带离开互锁) ---- */
            bool is_a_line = LineSensor_IsALine(raw);

            if (is_a_line && g_a_point_armed)
            {
                /* 看到A点粗线, 且"检测已武装" → 计数 */
                g_a_line_count++;
                if (g_a_line_count >= A_LINE_CONFIRM_CNT)
                {
                    /* 稳定检测到A点 */
                    if (g_lap_count == 0)
                    {
                        /* 第一次过A点 → 出发! */
                        g_lap_count      = 1;
                        g_a_line_count   = 0;
                        g_a_point_armed  = 0;   // ★ 卸除武装: 必须先离开A点才能再次检测
                        UART_Printf_Debug("[LF] A-point detected (start)\r\n");
                    }
                    else if (g_lap_count == 1)
                    {
                        /* 第二次过A点 → 一圈完成! */
                        g_lap_count = 2;
                        UART_Printf_Debug("[LF] A-point detected (finish), stopping\r\n");
                        g_lf_state = LF_STOPPING;
                    }
                }
            }
            else if (!is_a_line && !g_a_point_armed)
            {
                /* ★ 关键: 车已经离开了A点区域 → 重新武装, 允许下一次A点检测 */
                g_a_point_armed = 1;
                g_a_line_count  = 0;
            }
            else if (!is_a_line)
            {
                /* 不在A点上, 重置计数 (正常巡线中的短暂误触发恢复) */
                g_a_line_count = 0;
            }

            /* ---- 5. 保险: 超距强制停车 ---- */
            if (dist > (LAP_DISTANCE_MM + STOP_MARGIN_MM))
            {
                if (g_lap_count < 2)
                {
                    UART_Printf_Debug("[LF] SAFETY STOP: distance exceeded\r\n");
                    g_lf_state = LF_STOPPING;
                }
            }

            /* ---- 6. LED指示: 蓝灯闪烁 ---- */
            if ((g_sys_tick_ms / 500) % 2)
                DL_GPIO_setPins(GPIO_LED1_PORT, GPIO_LED1_LED1_PIN);
            else
                DL_GPIO_clearPins(GPIO_LED1_PORT, GPIO_LED1_LED1_PIN);

            break;
        }

        case LF_STOPPING:
        {
            /* 立即刹车 */
            g_target_speed_left  = 0;
            g_target_speed_right = 0;
            Motor_Brake();

            /* 计算总时间 */
            uint32_t lap_ms = g_sys_tick_ms - g_lap_start_ms;
            float lap_sec  = (float)lap_ms / 1000.0f;
            float lap_dist = Odometer_GetDistanceMM();

            /* LED: 红色 (到达) */
            LED_SetArrived();

            UART_Printf_Debug("\r\n================================\r\n");
            UART_Printf_Debug("  LAP COMPLETE!\r\n");
            UART_Printf_Debug("  Time:    %.2f s\r\n", lap_sec);
            UART_Printf_Debug("  Dist:    %.0f mm\r\n", lap_dist);
            UART_Printf_Debug("  Status:  A-point count=%d\r\n", g_lap_count);
            UART_Printf_Debug("================================\r\n");

            g_lf_state = LF_COMPLETE;
            break;
        }

        case LF_COMPLETE:
            /* 完成状态, 等待S2再次启动 */
            if (Button_IsS2Pressed())
            {
                /* 等待释放 */
                while (DL_GPIO_readPins(GPIO_SWITCH_S2_PORT,
                       GPIO_SWITCH_S2_S2_PIN) == 0) { }

                /* 重置到空闲 */
                Odometer_Reset();
                g_a_line_count = 0;
                g_lap_count    = 0;
                g_lap_start_ms = 0;

                LED_SetHome();
                UART_Printf_Debug("[LF] Reset, press S2 to start again\r\n");

                g_lf_state = LF_IDLE;
            }
            break;

        default:
            g_lf_state = LF_IDLE;
            break;
        }

        /* ---- 速度PID: 20ms刷新, 响应巡线PID的最新目标速度 ---- */
        PID_SpeedControl();
    }

    /* ---- 100ms任务: 里程计 + 调试 ---- */
    if (g_sys_tick_100ms)
    {
        g_sys_tick_100ms = 0;

        /* 更新里程计 */
        Odometer_Update();

        /* 调试输出 (每500ms) */
        if (g_lf_state == LF_RUNNING)
        {
            static uint8_t debug_cnt = 0;
            debug_cnt++;
            if (debug_cnt >= 5)
            {
                debug_cnt = 0;
                uint8_t raw = LineSensor_GetRaw();
                int16_t pos = LineSensor_GetPosition();
                float   dist = Odometer_GetDistanceMM();
                int16_t sL = Encoder_GetCountLeft();
                int16_t sR = Encoder_GetCountRight();

                UART_Printf_Debug("[LF] raw=0x%02X pos=%d "
                                  "target=%d/%d speed=%d/%d "
                                  "dist=%.0fmm lap=%d\r\n",
                                  raw, pos,
                                  g_target_speed_left, g_target_speed_right,
                                  sL, sR,
                                  dist, g_lap_count);
            }
        }
    }
}

/* ============================================================
 *  应用初始化
 * ============================================================ */
/* 外接电源稳定延迟 (80MHz ≈ 100ms)
 *  仅使用USB时无影响, 但外接5V电源时给电源轨留出稳定时间,
 *  防止电机启动电流导致BOR欠压复位 */
#define POWER_STABLE_DELAY_CYCLES   (8000000U)

void AppMain_init(void)
{
    /* 1. SysConfig硬件初始化 (时钟, GPIO, PWM, UART, 定时器, I2C) */
    SYSCFG_DL_init();

    /* 2. SysConfig leaves TIMA0 stopped. Set all motor inputs low before
     * allowing PWM output, so startup is coast rather than drive or brake. */
    Motor_Coast();
    DL_TimerA_startCounter(PWM_MOTOR_INST);

    /* 3. 外接电源稳定延迟 (防止BOR欠压复位循环) */
    delay_cycles(POWER_STABLE_DELAY_CYCLES);

    /* 4. 编码器初始化 */
    Encoder_Init();

    /* 5. 串口初始化 (仅调试输出UART0) */
    UART_Comm_Init();

    /* 6. PID初始化 */
    PID_InitAll();

    /* 7. 循迹模式初始化 */
    LineFollow_Init();

    /* 8. 使能全局中断 */
    NVIC_EnableIRQ(TIMER_0_INST_INT_IRQN);       /* TIMG0: 20ms系统节拍 */
    DL_TimerG_startCounter(TIMER_0_INST);          /* 启动定时器计数 */
    NVIC_EnableIRQ(GPIO_ENCODER_RIGHT_INT_IRQN);        /* GPIOA: 右编码器 */
    NVIC_EnableIRQ(GPIO_ENCODER_LEFT_INT_IRQN);         /* GPIOB: 左编码器 */
    NVIC_EnableIRQ(UART_LINE_SENSOR_INST_INT_IRQN);    /* UART1: 巡线传感器RX */
    __enable_irq();

    /* 9. 开机调试信息 */
    UART_Printf_Debug("\r\n================================\r\n");
    UART_Printf_Debug("  Ball Balance Car - Line Following (Task 2)\r\n");
    UART_Printf_Debug("  MCU: MSPM0G3507\r\n");
    UART_Printf_Debug("  Status: Initialized\r\n");
    UART_Printf_Debug("================================\r\n");
}

/* ============================================================
 *  应用主循环 - 循迹模式
 * ============================================================ */
void AppMain_run(void)
{
    LineFollow_StateMachine();
}
