/**
 * ============================================================
 *  uart_comm.c - 串口通信模块实现
 *  硬件: MSPM0G3507
 *
 *  当前仅使用UART0 (调试输出):
 *    UART0: PA10=TX, 115200-8N1, 轮询发送
 * ============================================================
 */

#include "uart_comm.h"
#include "ti_msp_dl_config.h"
#include <stdarg.h>
#include <stdio.h>

/* ============================================================
 *  串口初始化
 * ============================================================ */
void UART_Comm_Init(void)
{
    /* UART0已由SysConfig初始化, 无需额外设置 */
}

/* ============================================================
 *  UART0调试输出 (到电脑串口助手) - 轮询方式
 * ============================================================ */
void UART_SendByte_Debug(uint8_t data)
{
    while (DL_UART_isTXFIFOFull(UART_0_INST)) { }
    DL_UART_transmitData(UART_0_INST, data);
}

void UART_SendString_Debug(const char *str)
{
    if (str == NULL) return;
    while (*str)
    {
        UART_SendByte_Debug((uint8_t)(*str));
        str++;
    }
}

/* ============================================================
 *  调试格式化输出
 * ============================================================ */
void UART_Printf_Debug(const char *fmt, ...)
{
    char buf[128];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    UART_SendString_Debug(buf);
}
