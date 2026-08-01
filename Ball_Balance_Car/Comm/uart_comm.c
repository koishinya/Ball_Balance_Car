/**
 * ============================================================
 *  uart_comm.c - 串口输出实现
 *
 *  UART0: PA10 TX, 115200-8N1 (XDS110 backchannel)
 *  UART初始化由 SYSCFG_DL_init 完成, 这里只负责发送
 * ============================================================
 */

#include "uart_comm.h"
#include "ti_msp_dl_config.h"
#include <stdio.h>
#include <stdarg.h>

void UART_Comm_Init(void)
{
    /* UART0 已由 SYSCFG_DL_init 配置, 无需额外操作 */
}

void UART_SendByte(uint8_t c)
{
    DL_UART_Main_transmitData(UART_0_INST, c);
    while (DL_UART_Main_isBusy(UART_0_INST)) { }
}

void UART_SendStr(const char *s)
{
    while (*s)
    {
        UART_SendByte((uint8_t)*s++);
    }
}

void UART_Printf(const char *fmt, ...)
{
    char buf[160];   /* 足够长, 防止S状态行等被截断丢\r\n */
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    UART_SendStr(buf);
}
