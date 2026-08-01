/**
 * ============================================================
 *  Stepper_Balance 主程序 - 第7步: 摆球控制 + K230
 *
 *  硬件: MSPM0G3507 + D36A双路步进驱动 + MS42CG编码步进电机
 *  时钟: MCLK=80MHz, ULPCLK=40MHz, 定时器BUSCLK=80MHz
 *
 *  模块划分:
 *    BSP/bsp_stepper     开环步进脉冲驱动 (TIMA1 PWM)
 *    BSP/bsp_encoder     MS42CG编码器 (AB 4096/rev + PWM绝对角)
 *    APP/app_closed_loop 内环闭环角度伺服 (2ms, PID+梯形限速)
 *    APP/ball_control    外环摆球位置控制 (来帧即算, PD)
 *    APP/app_cmd         串口命令模块
 *    Comm/uart_comm      串口输出 (UART0 115200)
 *    Comm/uart_k230      K230串口接收 (UART3, 二进制帧 [0xAA,data1])
 *    Modules/pid         位置式PID
 *
 *  SysConfig外设 (empty.syscfg):
 *    PWM_STEP TIMA1/PA28  CAPTURE_ENC TIMG6/PB2  TIMER_CTRL TIMG7
 *    GPIO_ENC_AB PA13/PA31  GPIO_STEP_CTRL PB9/PB16
 *    UART_0 PA10/PA11  UART_K230 UART3/PA25
 * ============================================================
 */

#include "ti_msp_dl_config.h"
#include <stdint.h>
#include <stdbool.h>
#include "Comm/uart_comm.h"
#include "Comm/uart_k230.h"
#include "BSP/bsp_stepper.h"
#include "BSP/bsp_encoder.h"
#include "APP/app_closed_loop.h"
#include "APP/ball_control.h"
#include "APP/app_cmd.h"

/* ============================================================
 *  系统节拍 (TIMG7 1ms 中断)
 * ============================================================ */
static volatile uint32_t g_tick_ms          = 0;
static volatile uint8_t  g_tick_2ms         = 0;
static volatile uint8_t  g_tick_print        = 0;
static volatile uint16_t g_print_interval_ms = 500;   /* 打印间隔 (P命令可调) */

/**
 * @brief 设置编码器打印间隔 (调试用, P <ms> 命令)
 */
void Sys_SetPrintInterval(uint16_t ms)
{
    if (ms < 20) ms = 20;                 /* 最小20ms, 防刷屏 */
    g_print_interval_ms = ms;
}

/**
 * @brief 系统毫秒节拍 (TIMG7 1ms中断维护)
 */
uint32_t Sys_GetTickMs(void)
{
    return g_tick_ms;
}

void TIMG7_IRQHandler(void)
{
    if (DL_TimerG_getPendingInterrupt(TIMER_CTRL_INST) == DL_TIMERG_IIDX_ZERO)
    {
        g_tick_ms++;

        if ((g_tick_ms & 1) == 0)       /* 每2ms → 内环闭环控制 */
        {
            g_tick_2ms = 1;
        }
        if ((g_tick_ms % g_print_interval_ms) == 0)   /* 编码器打印 */
        {
            g_tick_print = 1;
        }
    }
}

/* ============================================================
 *  主函数
 * ============================================================ */
int main(void)
{
    /* 1. SysConfig硬件初始化 */
    SYSCFG_DL_init();

    /* 2. 使能中断 (编码器捕获ISR需运行以完成同步) */
    NVIC_EnableIRQ(PWM_STEP_INST_INT_IRQN);      /* TIMA1 步进脉冲 */
    NVIC_EnableIRQ(CAPTURE_ENC_INST_INT_IRQN);   /* TIMG6 捕获 */
    NVIC_EnableIRQ(TIMER_CTRL_INST_INT_IRQN);    /* TIMG7 1ms节拍 */
    NVIC_EnableIRQ(GPIO_ENC_AB_INT_IRQN);        /* GPIOA 编码器A/B */
    NVIC_EnableIRQ(UART_K230_INST_INT_IRQN);     /* UART3 K230接收 */
    __enable_irq();

    /* 3. 模块初始化 */
    Stepper_Init();
    Encoder_Init();          /* 内部启动捕获定时器, 读取PWM绝对角基准 */
    CL_Init();               /* 内环闭环PID初始化 */
    BallCtrl_Init();         /* 外环摆球控制初始化 */
    CMD_Init();              /* 命令模块 */
    K230_UART_Init();        /* K230串口 (UART3) */

    /* 4. 启动1ms控制节拍 */
    DL_TimerG_startCounter(TIMER_CTRL_INST);

    /* 5. 启动信息 */
    UART_SendStr("\r\n================================\r\n");
    UART_SendStr("  Stepper Balance - Step 7\r\n");
    UART_SendStr("  Ball control (outer loop, sim)\r\n");
    UART_Printf("  Microstep: %d (%d ppr)\r\n",
                D36A_MICROSTEP, D36A_STEPS_PER_REV);
    UART_SendStr("================================\r\n");
    UART_SendStr("  A <deg> | T <mm> | B <mm> | Z | M | P | X | D | E | S | H\r\n");

    /* 6. 主循环 */
    while (1)
    {
        CMD_Poll();          /* 串口命令 */

        if (g_tick_2ms)
        {
            g_tick_2ms = 0;
            CL_Update();     /* 内环闭环控制 (2ms) */
        }

        if (g_tick_print)
        {
            g_tick_print = 0;
            UART_Printf("[ENC] cnt=%d ang_x10=%d pwm_x10=%d\r\n",
                        Encoder_GetCount(),
                        (int)(Encoder_GetAngleDeg() * 10.0f),
                        (int)(Encoder_GetPwmAbsAngleDeg() * 10.0f));
        }
    }
}
