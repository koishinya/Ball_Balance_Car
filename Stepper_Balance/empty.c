/**
 * ============================================================
 *  Stepper_Balance 主程序 - 第5步: 命令模块
 *
 *  硬件: MSPM0G3507 + D36A双路步进驱动 + MS42CG编码步进电机
 *  时钟: MCLK=80MHz, ULPCLK=40MHz, 定时器BUSCLK=80MHz
 *
 *  模块划分:
 *    BSP/bsp_stepper     开环步进脉冲驱动 (TIMA1 PWM)
 *    BSP/bsp_encoder     MS42CG编码器 (AB 4096/rev + PWM绝对角 + Z)
 *    APP/app_closed_loop 闭环角度伺服 (2ms, PID+梯形限速)
 *    APP/app_cmd         串口命令模块
 *    Comm/uart_comm      串口输出 (UART0 115200)
 *    Modules/pid         位置式PID
 *
 *  SysConfig外设 (empty.syscfg):
 *    PWM_STEP TIMA1/PA28  CAPTURE_ENC TIMG6/PB2  TIMER_CTRL TIMG7
 *    GPIO_ENC_AB PA13/PA31  GPIO_ENC_Z PB15  GPIO_STEP_CTRL PB9/PB16
 *    UART_0 PA10/PA11
 * ============================================================
 */

#include "ti_msp_dl_config.h"
#include <stdint.h>
#include <stdbool.h>
#include "Comm/uart_comm.h"
#include "BSP/bsp_stepper.h"
#include "BSP/bsp_encoder.h"
#include "APP/app_closed_loop.h"
#include "APP/app_cmd.h"

/* ============================================================
 *  系统节拍 (TIMG7 1ms 中断)
 * ============================================================ */
static volatile uint32_t g_tick_ms    = 0;
static volatile uint8_t  g_tick_2ms   = 0;
static volatile uint8_t  g_tick_500ms = 0;

void TIMG7_IRQHandler(void)
{
    if (DL_TimerG_getPendingInterrupt(TIMER_CTRL_INST) == DL_TIMERG_IIDX_ZERO)
    {
        g_tick_ms++;

        if ((g_tick_ms & 1) == 0)       /* 每2ms → 闭环控制 */
        {
            g_tick_2ms = 1;
        }
        if ((g_tick_ms % 500) == 0)     /* 每500ms → 编码器打印 */
        {
            g_tick_500ms = 1;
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
    NVIC_EnableIRQ(GPIO_ENC_Z_INT_IRQN);         /* GPIOB 编码器Z */
    __enable_irq();

    /* 3. 模块初始化 */
    Stepper_Init();
    Encoder_Init();          /* 内部启动捕获定时器, 读取PWM绝对角基准 */
    CL_Init();               /* 闭环PID初始化 */
    CMD_Init();              /* 命令模块 */

    /* 4. 启动1ms控制节拍 */
    DL_TimerG_startCounter(TIMER_CTRL_INST);

    /* 5. 启动信息 */
    UART_SendStr("\r\n================================\r\n");
    UART_SendStr("  Stepper Balance - Step 5\r\n");
    UART_SendStr("  Closed-loop + S2 calibration\r\n");
    UART_Printf("  Microstep: %d (%d ppr)\r\n",
                D36A_MICROSTEP, D36A_STEPS_PER_REV);
    UART_SendStr("================================\r\n");
    UART_SendStr("  A <deg> servo | Z zero | M <n> <rate> | X | D | E | S | H\r\n");

    /* 6. 主循环 */
    while (1)
    {
        CMD_Poll();          /* 串口命令 */

        if (g_tick_2ms)
        {
            g_tick_2ms = 0;
            CL_Update();     /* 闭环控制 (2ms) */
        }

        if (g_tick_500ms)
        {
            g_tick_500ms = 0;
            UART_Printf("[ENC] cnt=%d ang_x10=%d pwm_x10=%d z=%d\r\n",
                        Encoder_GetCount(),
                        (int)(Encoder_GetAngleDeg() * 10.0f),
                        (int)(Encoder_GetPwmAbsAngleDeg() * 10.0f),
                        Encoder_GetZCount());
        }
    }
}
