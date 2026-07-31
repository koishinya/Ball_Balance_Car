/**
 * ============================================================
 *  Stepper_Balance 主程序 - 第1步: 外设配置自检
 *
 *  硬件: MSPM0G3507 + D36A双路步进驱动 + MS42CG编码步进电机
 *  时钟: MCLK=80MHz (SYSOSC→PLL), ULPCLK=40MHz, 定时器BUSCLK=80MHz
 *
 *  SysConfig外设分配 (empty.syscfg):
 *    PWM_STEP    TIMA1 CCP0 PA28   步进脉冲 (32细分=6400脉冲/圈)
 *    CAPTURE_ENC TIMG6 CCP0 PB2    编码器PWM绝对角 (占空比→0~360°)
 *    TIMER_CTRL  TIMG7             1ms控制节拍 (角度PID周期)
 *    GPIO_ENC_AB PORTA PA13/PA31   编码器A/B正交 (双边沿中断, 4x解码)
 *    GPIO_ENC_Z  PORTB PB15        编码器Z零点脉冲
 *    GPIO_STEP_CTRL PORTB PB9/PB16 DIR方向 / EN使能(高=锁轴)
 *    UART_0      UART0 PA10/PA11   调试串口 115200-8N1 (backchannel)
 *
 *  第1步仅验证外设初始化与串口输出, 电机动作逻辑从第2步开始。
 * ============================================================
 */

#include "ti_msp_dl_config.h"
#include <stdint.h>

/* ============================================================
 *  串口输出 (UART0, PA10 TX, 115200)
 * ============================================================ */
static void UART_SendByte(uint8_t c)
{
    DL_UART_Main_transmitData(UART_0_INST, c);
    while (DL_UART_Main_isBusy(UART_0_INST)) { }
}

static void UART_SendStr(const char *s)
{
    while (*s)
    {
        UART_SendByte((uint8_t)*s++);
    }
}

/* ============================================================
 *  中断占位 (第2~4步实现真实逻辑)
 *
 *  TIMA1_IRQHandler : 步进脉冲ZERO中断 (脉冲计数/变频)
 *  TIMG6_IRQHandler : 编码器绝对角捕获 (CC1_DN+ZERO)
 *  TIMG7_IRQHandler : 1ms控制节拍
 *  GROUP1_IRQHandler: 编码器A/B/Z GPIO中断
 * ============================================================ */
void TIMA1_IRQHandler(void) { }
void TIMG6_IRQHandler(void) { }
void TIMG7_IRQHandler(void) { }
void GROUP1_IRQHandler(void) { }

/* ============================================================
 *  主函数
 * ============================================================ */
int main(void)
{
    /* 1. SysConfig硬件初始化 (GPIO, SYSCTL, PWM, 捕获, 定时器, UART) */
    SYSCFG_DL_init();

    /* 2. 使能中断 */
    NVIC_EnableIRQ(CAPTURE_ENC_INST_INT_IRQN);   /* TIMG6 捕获 */
    NVIC_EnableIRQ(TIMER_CTRL_INST_INT_IRQN);    /* TIMG7 1ms节拍 */
    NVIC_EnableIRQ(GPIO_ENC_AB_INT_IRQN);        /* GPIOA 编码器A/B */
    NVIC_EnableIRQ(GPIO_ENC_Z_INT_IRQN);         /* GPIOB 编码器Z */
    __enable_irq();

    /* 3. 启动捕获与控制节拍定时器
     *    (PWM_STEP 第1步不启动, 防止电机误动作; 第2步开环验证时再启动) */
    DL_TimerG_startCounter(CAPTURE_ENC_INST);
    DL_TimerG_startCounter(TIMER_CTRL_INST);

    /* 4. 串口就绪信息 */
    UART_SendStr("\r\n================================\r\n");
    UART_SendStr("  Stepper Balance - Step 1\r\n");
    UART_SendStr("  MCU: MSPM0G3507\r\n");
    UART_SendStr("  Clk: MCLK 80MHz / ULPCLK 40MHz\r\n");
    UART_SendStr("  PWM_STEP  : TIMA1 PA28\r\n");
    UART_SendStr("  CAPTURE   : TIMG6 PB2\r\n");
    UART_SendStr("  TIMER_CTRL: TIMG7 1ms\r\n");
    UART_SendStr("  ENC AB    : PA13 PA31\r\n");
    UART_SendStr("  ENC Z     : PB15\r\n");
    UART_SendStr("  DIR / EN  : PB9 PB16\r\n");
    UART_SendStr("  UART0     : PA10/PA11 115200\r\n");
    UART_SendStr("  Status    : Peripherals OK\r\n");
    UART_SendStr("================================\r\n");

    /* 5. 主循环 (中断驱动, 空闲休眠) */
    while (1)
    {
        __WFE();
    }
}
