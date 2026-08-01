/**
 * ============================================================
 *  uart_k230.c - K230 视觉串口接收实现
 *
 *  UART3 RX (PA25) 中断接收 → 二进制帧 [0xAA, data1] → 映射mm → 外环
 *
 *  参照小车 UART_LINE_SENSOR 的 RX FIFO 处理模式:
 *    - 溢出中断 → 重新同步 (等下一个0xAA帧头)
 *    - FIFO 非空 → 逐个字节, 状态机: 等0xAA → 读数据字节
 * ============================================================
 */

#include "uart_k230.h"
#include "ti_msp_dl_config.h"
#include "APP/ball_control.h"

/* 0=等待帧头0xAA, 1=已收到帧头, 下一字节为数据 */
static volatile uint8_t g_expect_data = 0;

/* ============================================================
 *  UART3 中断 - K230 数据接收
 * ============================================================ */
void UART3_IRQHandler(void)
{
    /* 溢出处理 (清状态, 重新同步等帧头) */
    uint32_t status = DL_UART_getEnabledInterruptStatus(
        UART_K230_INST, DL_UART_INTERRUPT_OVERRUN_ERROR);
    if ((status & DL_UART_INTERRUPT_OVERRUN_ERROR) != 0U)
    {
        g_expect_data = 0;
        DL_UART_clearInterruptStatus(UART_K230_INST,
                                     DL_UART_INTERRUPT_OVERRUN_ERROR);
    }

    /* 逐字节收FIFO */
    while (!DL_UART_isRXFIFOEmpty(UART_K230_INST))
    {
        uint8_t byte = DL_UART_receiveData(UART_K230_INST);

        if (!g_expect_data)
        {
            /* 等帧头 */
            if (byte == K230_FRAME_HEADER)
            {
                g_expect_data = 1;
            }
        }
        else
        {
            /* 收到数据字节 = data1 (mm, 从左端算) */
            g_expect_data = 0;

            float x_mm = (float)byte - K230_CENTER_OFFSET;  /* 转成从中心 */
            BallCtrl_SetBallPos(x_mm);
        }
    }
}

/* ============================================================
 *  初始化 (UART3 由 SYSCFG_DL_init 配置, 这里清状态)
 * ============================================================ */
void K230_UART_Init(void)
{
    g_expect_data = 0;
}
