/**
 * ============================================================
 *  uart_comm.h - 串口输出模块
 *  硬件: MSPM0G3507 UART0 (PA10 TX, 115200-8N1, backchannel)
 * ============================================================
 */

#ifndef __UART_COMM_H__
#define __UART_COMM_H__

#include <stdint.h>

/**
 * @brief 串口初始化 (SYSCFG_DL_init已配置, 此处可扩展)
 */
void UART_Comm_Init(void);

/**
 * @brief 发送单字节
 */
void UART_SendByte(uint8_t c);

/**
 * @brief 发送字符串
 */
void UART_SendStr(const char *s);

/**
 * @brief 格式化输出 (仅支持整数: %d/%c/%s/%x, 无%f/%u)
 * @note  TI最小libc不支持%f与%u, 浮点请先转整数(×10)再打印
 */
void UART_Printf(const char *fmt, ...);

#endif /* __UART_COMM_H__ */
