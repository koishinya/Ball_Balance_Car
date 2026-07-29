/**
 * ============================================================
 *  uart_comm.c - 串口通信模块实现
 *  硬件: MSPM0G3507
 *  
 *  双UART:
 *    UART1 (K230, 双向): PB4=TX, PB7=RX, 115200-8N1
 *    UART0 (调试, 只发): PA10=TX, 115200-8N1
 *  
 *  UART1使用中断接收, 环形缓冲区
 *  UART0只做发送, 轮询方式
 * ============================================================
 */

#include "uart_comm.h"
#include "ti_msp_dl_config.h"
#include <string.h>
#include <stdarg.h>
#include <stdio.h>

/* ============================================================
 *  环形接收缓冲区 (UART1 - K230发来的指令)
 * ============================================================ */
static uint8_t  g_rx_buf[UART_RX_BUF_SIZE];
static volatile uint16_t g_rx_head = 0;
static volatile uint16_t g_rx_tail = 0;

/* ============================================================
 *  串口初始化
 * ============================================================ */
void UART_Comm_Init(void)
{
    /* 清空接收缓冲区 */
    g_rx_head = 0;
    g_rx_tail = 0;
    memset(g_rx_buf, 0, UART_RX_BUF_SIZE);

    /* 使能UART1接收中断 (K230指令) */
    NVIC_EnableIRQ(UART_K230_INST_INT_IRQN);

    /* UART0只发不收, 无需中断 */
}

/* ============================================================
 *  UART1发送 (到K230) - 轮询方式
 * ============================================================ */
void UART_SendByte_K230(uint8_t data)
{
    while (DL_UART_isTXFIFOFull(UART_K230_INST)) { }
    DL_UART_transmitData(UART_K230_INST, data);
}

void UART_SendString_K230(const char *str)
{
    if (str == NULL) return;
    while (*str)
    {
        UART_SendByte_K230((uint8_t)(*str));
        str++;
    }
}

/* ============================================================
 *  UART1接收 (从K230) - 非阻塞, 从环形缓冲区读
 * ============================================================ */
bool UART_ReceiveByte_K230(uint8_t *data)
{
    if (data == NULL) return false;

    /* 关中断 */
    NVIC_DisableIRQ(UART_K230_INST_INT_IRQN);

    if (g_rx_head == g_rx_tail)
    {
        NVIC_EnableIRQ(UART_K230_INST_INT_IRQN);
        return false;  // 空
    }

    *data = g_rx_buf[g_rx_tail];
    g_rx_tail = (g_rx_tail + 1) % UART_RX_BUF_SIZE;

    NVIC_EnableIRQ(UART_K230_INST_INT_IRQN);
    return true;
}

void UART_FlushRx_K230(void)
{
    NVIC_DisableIRQ(UART_K230_INST_INT_IRQN);
    g_rx_head = 0;
    g_rx_tail = 0;
    NVIC_EnableIRQ(UART_K230_INST_INT_IRQN);
}

/* ============================================================
 *  UART1接收中断 (K230指令)
 *  
 *  中断函数名由SysConfig生成:
 *  UART_K230_INST_IRQHandler
 * ============================================================ */
void UART_K230_INST_IRQHandler(void)
{
    if (DL_UART_getEnabledInterruptStatus(UART_K230_INST, DL_UART_INTERRUPT_RX))
    {
        uint8_t rx_data = DL_UART_receiveData(UART_K230_INST);

        /* 写入环形缓冲区 */
        uint16_t next = (g_rx_head + 1) % UART_RX_BUF_SIZE;
        if (next != g_rx_tail)
        {
            g_rx_buf[g_rx_head] = rx_data;
            g_rx_head = next;
        }
        /* 缓冲区满则丢弃 */
    }

    DL_UART_clearInterruptStatus(UART_K230_INST, DL_UART_INTERRUPT_RX);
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
