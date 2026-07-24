/**
 * ============================================================
 *  app_main.c - 送药小车正式应用
 *  
 *  功能概述:
 *    1. 通过UART1接收K230视觉模块指令
 *    2. 状态机管理送药任务全流程
 *    3. PID速度闭环控制两个电机
 *    4. 编码器里程计用于精确运动控制
 *    5. GPIO中断解码编码器AB相
 *    6. TIMG0定时器产生10ms系统节拍
 *    7. LED指示当前工作状态
 *  
 *  硬件: MSPM0G3507 + AT8236×2 + HG310编码器(500PPR)
 * ============================================================
 */

#include "app_main.h"
#include "ti_msp_dl_config.h"
#include "../Modules/motor.h"
#include "../Modules/pid.h"
#include "../Modules/uart_comm.h"

/* ============================================================
 *  系统节拍变量 (供中断和主循环共享)
 * ============================================================ */
volatile uint8_t  g_sys_tick_100ms = 0;
volatile uint32_t g_sys_tick_ms    = 0;

volatile task_state_t g_task_state = TASK_IDLE;

/* ============================================================
 *  PID控制器实例
 * ============================================================ */
static pid_ctrl_t g_pid_left;
static pid_ctrl_t g_pid_right;

/* ============================================================
 *  目标速度 (编码器脉冲/100ms)
 * ============================================================ */
static int16_t g_target_speed_left  = 0;
static int16_t g_target_speed_right = 0;

/* ============================================================
 *  运动控制命令队列
 * ============================================================ */
static move_cmd_t g_move_cmd = MOVE_STOP;

/* ============================================================
 *  PID参数 (实测校准)
 * ============================================================ */
#define PID_KP              0.8f
#define PID_KI              0.05f
#define PID_KD              0.1f
#define PID_INT_LIMIT       500.0f
#define PID_OUTPUT_LIMIT    2000.0f

/* ============================================================
 *  速度常量 (脉冲数/100ms)
 * ============================================================ */
#define SPEED_SLOW          200     // 低速 (寻线/靠近)
#define SPEED_NORMAL        500     // 中速 (直行)
#define SPEED_TURN          300     // 转弯速度
#define SPEED_BACK          400     // 后退

/* ============================================================
 *  转弯脉冲计数 (实测校准)
 * ============================================================ */
#define PULSES_TURN_90      2500    // 原地转90度所需脉冲数
#define PULSES_TURN_180     5000    // 原地转180度所需脉冲数

/* ============================================================
 *  中断服务函数
 * ============================================================ */

/**
 * TIMG0定时器中断 - 10ms系统节拍
 * SysConfig名称: TIMER_0_INST_IRQHandler → TIMG0_IRQHandler
 */
void TIMG0_IRQHandler(void)
{
    /* 清除中断标志 */
    DL_Timer_clearInterruptStatus(TIMER_0_INST, DL_TIMER_INTERRUPT_LOAD_EVENT);

    /* 累计毫秒数 */
    g_sys_tick_ms++;

    /* 每100ms置位标志 (用于PID控制周期) */
    if ((g_sys_tick_ms % SYSTICK_100MS) == 0)
    {
        g_sys_tick_100ms = 1;
    }
}

/* ============================================================
 *  PID初始化 (左右两个控制器)
 * ============================================================ */
void PID_InitAll(void)
{
    PID_Init(&g_pid_left,  PID_KP, PID_KI, PID_KD,
             PID_INT_LIMIT, PID_OUTPUT_LIMIT);
    PID_Init(&g_pid_right, PID_KP, PID_KI, PID_KD,
             PID_INT_LIMIT, PID_OUTPUT_LIMIT);
}

/* ============================================================
 *  PID速度控制 (每100ms在状态机中调用)
 *  
 *  读取编码器计数值 (周期模式, 读取后自动清零),
 *  作为"实际速度"输入PID, 输出PWM控制量
 * ============================================================ */
void PID_SpeedControl(void)
{
    /* 读取编码器周期计数值 (= 过去100ms的脉冲数 = 速度) */
    int16_t speed_left  = Encoder_GetCountLeft();
    int16_t speed_right = Encoder_GetCountRight();

    /* PID计算, 得到PWM控制量 */
    int16_t pwm_left  = PID_Compute(&g_pid_left,
                                    (float)g_target_speed_left, (float)speed_left);
    int16_t pwm_right = PID_Compute(&g_pid_right,
                                    (float)g_target_speed_right, (float)speed_right);

    /* 设置电机PWM */
    Motor_SetSpeed(pwm_left, pwm_right);
}

/* ============================================================
 *  运动控制辅助函数
 * ============================================================ */

static void MoveForward(int16_t speed)
{
    g_target_speed_left  = speed;
    g_target_speed_right = speed;
    g_move_cmd = MOVE_FORWARD;
}

static void MoveBackward(int16_t speed)
{
    g_target_speed_left  = -speed;
    g_target_speed_right = -speed;
    g_move_cmd = MOVE_BACKWARD;
}

static void MoveStop(void)
{
    g_target_speed_left  = 0;
    g_target_speed_right = 0;
    g_move_cmd = MOVE_STOP;
    Motor_Brake();
}

/**
 * 原地左转: 左轮后退, 右轮前进
 */
static void TurnLeft(int16_t speed)
{
    g_target_speed_left  = -speed;
    g_target_speed_right =  speed;
    g_move_cmd = MOVE_TURN_LEFT;
}

/**
 * 原地右转: 左轮前进, 右轮后退
 */
static void TurnRight(int16_t speed)
{
    g_target_speed_left  =  speed;
    g_target_speed_right = -speed;
    g_move_cmd = MOVE_TURN_RIGHT;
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

void LED_SetError(void)
{
    /* 红灯闪烁: 由主循环控制, 这里先亮红灯 */
    DL_GPIO_clearPins(GPIO_LED2_BLUE_PORT,
        GPIO_LED2_BLUE_LED2_BLUE_PIN);
    DL_GPIO_clearPins(GPIO_LED2_GREEN_PORT,
        GPIO_LED2_GREEN_LED2_GREEN_PIN);
    DL_GPIO_setPins(GPIO_LED2_RED_PORT,
        GPIO_LED2_RED_LED2_RED_PIN);
}

/* ============================================================
 *  K230指令处理
 * ============================================================ */
void Process_Command(uint8_t cmd)
{
    switch (cmd)
    {
    case CMD_FORWARD:
        /* 前进 (巡线中直行) */
        MoveForward(SPEED_NORMAL);
        UART_Printf_Debug("[CMD] Forward\r\n");
        break;

    case CMD_BACKWARD:
        /* 后退 */
        MoveBackward(SPEED_BACK);
        UART_Printf_Debug("[CMD] Backward\r\n");
        break;

    case CMD_TURN_LEFT:
        /* 原地左转 (K230发此指令表示需要转弯) */
        TurnLeft(SPEED_TURN);
        UART_Printf_Debug("[CMD] Turn Left\r\n");
        break;

    case CMD_TURN_RIGHT:
        /* 原地右转 */
        TurnRight(SPEED_TURN);
        UART_Printf_Debug("[CMD] Turn Right\r\n");
        break;

    case CMD_STOP:
        /* 停止 */
        MoveStop();
        UART_Printf_Debug("[CMD] Stop\r\n");
        break;

    case CMD_START_TASK:
        /* 开始送药任务 */
        if (g_task_state == TASK_IDLE)
        {
            g_task_state = TASK_GOING;
            LED_SetBlue();
            UART_Printf_Debug("[TASK] Start delivery\r\n");
            UART_SendString_K230("START\r\n");
        }
        break;

    case CMD_ARRIVED:
        /* K230通知: 到达目标病房 */
        if (g_task_state == TASK_GOING)
        {
            g_task_state = TASK_ARRIVED;
            MoveStop();
            LED_SetArrived();
            UART_Printf_Debug("[TASK] Arrived at destination\r\n");
            UART_SendString_K230("ARRIVED\r\n");
        }
        break;

    case CMD_COMPLETE_UNLOAD:
        /* 卸药完成, 开始返回 */
        if (g_task_state == TASK_ARRIVED)
        {
            g_task_state = TASK_RETURNING;
            LED_SetBlue();
            UART_Printf_Debug("[TASK] Returning home\r\n");
            UART_SendString_K230("RETURN\r\n");
        }
        break;

    case CMD_AT_HOME:
        /* K230通知: 已回到药房 */
        if (g_task_state == TASK_RETURNING)
        {
            g_task_state = TASK_BACK_HOME;
            MoveStop();
            LED_SetHome();
            UART_Printf_Debug("[TASK] Back home\r\n");
            UART_SendString_K230("HOME\r\n");
        }
        break;

    case CMD_EMERGENCY_STOP:
        /* 紧急停止 */
        g_task_state = TASK_EMERGENCY;
        MoveStop();
        LED_SetError();
        UART_Printf_Debug("[CMD] EMERGENCY STOP\r\n");
        UART_SendString_K230("EMERGENCY\r\n");
        break;

    case CMD_NEW_TASK:
        /* 新任务: 重置状态机 */
        g_task_state = TASK_IDLE;
        MoveStop();
        Motor_ResetOdometer();
        LED_SetBlue();
        UART_Printf_Debug("[TASK] Reset for new task\r\n");
        break;

    default:
        /* 未知指令 */
        UART_Printf_Debug("[CMD] Unknown: 0x%02X\r\n", cmd);
        break;
    }
}

/* ============================================================
 *  状态机更新 (每100ms在AppMain_run中调用)
 * ============================================================ */
void Task_StateMachine_Update(void)
{
    /* 执行PID速度控制 (仅当不处于停止/紧急状态时) */
    if (g_task_state != TASK_ARRIVED &&
        g_task_state != TASK_BACK_HOME &&
        g_task_state != TASK_EMERGENCY)
    {
        PID_SpeedControl();
    }

    /* 根据任务状态更新LED (呼吸/闪烁效果) */
    switch (g_task_state)
    {
    case TASK_GOING:
    case TASK_RETURNING:
        /* 运动中: 蓝色LED闪烁 (利用系统节拍交替亮灭) */
        if ((g_sys_tick_ms / 500) % 2)
        {
            DL_GPIO_setPins(GPIO_LED1_PORT, GPIO_LED1_LED1_PIN);
        }
        else
        {
            DL_GPIO_clearPins(GPIO_LED1_PORT, GPIO_LED1_LED1_PIN);
        }
        break;

    case TASK_ARRIVED:
        /* 到达: 红色LED常亮 (已在CMD_ARRIVED中设置) */
        DL_GPIO_setPins(GPIO_LED1_PORT, GPIO_LED1_LED1_PIN);
        break;

    case TASK_BACK_HOME:
        /* 回到药房: 绿色LED常亮 */
        DL_GPIO_clearPins(GPIO_LED1_PORT, GPIO_LED1_LED1_PIN);
        break;

    case TASK_EMERGENCY:
        /* 紧急: 快速闪烁所有灯 */
        if ((g_sys_tick_ms / 100) % 2)
        {
            DL_GPIO_setPins(GPIO_LED1_PORT, GPIO_LED1_LED1_PIN);
            DL_GPIO_setPins(GPIO_LED2_BLUE_PORT, GPIO_LED2_BLUE_LED2_BLUE_PIN);
            DL_GPIO_setPins(GPIO_LED2_RED_PORT, GPIO_LED2_RED_LED2_RED_PIN);
            DL_GPIO_setPins(GPIO_LED2_GREEN_PORT, GPIO_LED2_GREEN_LED2_GREEN_PIN);
        }
        else
        {
            DL_GPIO_clearPins(GPIO_LED1_PORT, GPIO_LED1_LED1_PIN);
            DL_GPIO_clearPins(GPIO_LED2_BLUE_PORT, GPIO_LED2_BLUE_LED2_BLUE_PIN);
            DL_GPIO_clearPins(GPIO_LED2_RED_PORT, GPIO_LED2_RED_LED2_RED_PIN);
            DL_GPIO_clearPins(GPIO_LED2_GREEN_PORT, GPIO_LED2_GREEN_LED2_GREEN_PIN);
        }
        break;

    case TASK_IDLE:
    default:
        /* 空闲: LED1熄灭 */
        DL_GPIO_clearPins(GPIO_LED1_PORT, GPIO_LED1_LED1_PIN);
        break;
    }
}

/* ============================================================
 *  应用初始化
 * ============================================================ */
void AppMain_init(void)
{
    /* 1. SysConfig硬件初始化 (时钟, GPIO, PWM, UART, 定时器等) */
    SYSCFG_DL_init();

    /* 2. 电机初始化 (刹车状态) */
    Motor_Init();

    /* 3. 编码器初始化 */
    Encoder_Init();

    /* 4. 串口初始化 (使能中断接收) */
    UART_Comm_Init();

    /* 5. PID初始化 */
    PID_InitAll();

    /* 6. 使能全局中断 */
    NVIC_EnableIRQ(TIMER_0_INST_INT_IRQN);       /* TIMG0: 10ms系统节拍 */
    NVIC_EnableIRQ(GPIO_ENCODER_RIGHT_INT_IRQN); /* GPIOA: 右编码器 */
    NVIC_EnableIRQ(GPIO_ENCODER_LEFT_INT_IRQN);  /* GPIOB: 左编码器 */
    NVIC_EnableIRQ(UART_K230_INST_INT_IRQN);     /* UART1: K230指令 */
    __enable_irq();

    /* 7. 初始状态: 蓝色LED */
    LED_SetBlue();

    /* 8. 开机调试信息 */
    UART_Printf_Debug("\r\n================================\r\n");
    UART_Printf_Debug("  Drug Delivery Car v1.0\r\n");
    UART_Printf_Debug("  MCU: MSPM0G3507\r\n");
    UART_Printf_Debug("  Status: Initialized\r\n");
    UART_Printf_Debug("================================\r\n");
}

/* ============================================================
 *  应用主循环
 * ============================================================ */
void AppMain_run(void)
{
    uint8_t rx_byte;

    /* ---- 1. 处理K230发来的指令 ---- */
    if (UART_ReceiveByte_K230(&rx_byte))
    {
        Process_Command(rx_byte);
    }

    /* ---- 2. 每100ms执行一次状态机和PID控制 ---- */
    if (g_sys_tick_100ms)
    {
        g_sys_tick_100ms = 0;

        Task_StateMachine_Update();

        /* ---- 3. 调试输出: 每500ms打印一次状态 ---- */
        static uint8_t debug_cnt = 0;
        debug_cnt++;
        if (debug_cnt >= 5)  // 每500ms
        {
            debug_cnt = 0;
            int16_t sL = Encoder_GetCountLeft();
            int16_t sR = Encoder_GetCountRight();
            (void)sL; (void)sR;  // 避免未使用变量警告
            /* 调试信息, 可根据需要取消注释 */
            /* UART_Printf_Debug("[%lu] State=%d, L=%d, R=%d\r\n",
                              g_sys_tick_ms, g_task_state, sL, sR); */
        }
    }
}
