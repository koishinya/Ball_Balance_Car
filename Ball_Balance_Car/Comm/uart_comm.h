/**
 * ============================================================
 *  uart_comm.h - 串口通信模块
 *  硬件: MSPM0G3507
 *
 *  当前仅使用UART0 (调试输出):
 *    UART0: PA10=TX, 115200-8N1, 只发不收
 * ============================================================
 */

#ifndef __UART_COMM_H__
#define __UART_COMM_H__

#include <stdint.h>
#include <stdbool.h>

/* ============================================================
 *  函数声明
 * ============================================================ */

/** @brief 串口初始化 (UART0调试输出) */
void UART_Comm_Init(void);

/** @brief 通过UART0发送字节到调试串口 */
void UART_SendByte_Debug(uint8_t data);

/** @brief 通过UART0发送字符串到调试串口 */
void UART_SendString_Debug(const char *str);

/** @brief 调试格式化输出 (基于sprintf) */
void UART_Printf_Debug(const char *fmt, ...);

#endif /* __UART_COMM_H__ */
