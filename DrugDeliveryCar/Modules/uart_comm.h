/**
 * ============================================================
 *  uart_comm.h - 串口通信模块
 *  硬件: MSPM0G3507
 *  
 *  双UART设计:
 *    UART1 (K230通信): PB4=TX, PB7=RX, 115200-8N1, 双向
 *    UART0 (调试输出): PA10=TX only, 115200-8N1, 只发不收
 *  
 *  通信协议 (K230 ↔ MSPM0):
 *  ┌──────┬──────────┬──────────────────────────────────┐
 *  │ 指令  │ ASCII    │ 说明                             │
 *  ├──────┼──────────┼──────────────────────────────────┤
 *  │ 'F'  │ 0x46     │ 前进(巡线中直行)                  │
 *  │ 'B'  │ 0x42     │ 后退                              │
 *  │ 'L'  │ 0x4C     │ 原地左转                          │
 *  │ 'R'  │ 0x52     │ 原地右转                          │
 *  │ 'S'  │ 0x53     │ 停止(刹车)                        │
 *  │ 'G'  │ 0x47     │ 开始送药任务(出发)                │
 *  │ 'D'  │ 0x44     │ 到达目标病房(亮红灯等卸药)        │
 *  │ 'C'  │ 0x43     │ 卸药完成(开始返回)                │
 *  │ 'H'  │ 0x48     │ 已回到药房(亮绿灯)                │
 *  │ 'X'  │ 0x58     │ 紧急停止                          │
 *  │ 'N'  │ 0x4E     │ 新任务(重置到空闲)                │
 *  └──────┴──────────┴──────────────────────────────────┘
 * ============================================================
 */

#ifndef __UART_COMM_H__
#define __UART_COMM_H__

#include <stdint.h>
#include <stdbool.h>

/* ============================================================
 *  缓冲区大小
 * ============================================================ */
#define UART_RX_BUF_SIZE    32
#define UART_TX_BUF_SIZE    128

/* ============================================================
 *  指令宏
 * ============================================================ */
#define CMD_FORWARD         'F'
#define CMD_BACKWARD        'B'
#define CMD_TURN_LEFT       'L'
#define CMD_TURN_RIGHT      'R'
#define CMD_STOP            'S'
#define CMD_START_TASK      'G'
#define CMD_ARRIVED         'D'
#define CMD_COMPLETE_UNLOAD 'C'
#define CMD_AT_HOME         'H'
#define CMD_EMERGENCY_STOP  'X'
#define CMD_NEW_TASK        'N'

/* ============================================================
 *  函数声明
 * ============================================================ */

/** @brief 串口初始化 (UART1=K230双向 + UART0=调试只发) */
void UART_Comm_Init(void);

/** @brief 通过UART1发送字节到K230 */
void UART_SendByte_K230(uint8_t data);

/** @brief 通过UART1发送字符串到K230 */
void UART_SendString_K230(const char *str);

/** @brief 从K230接收一个字节 (非阻塞) */
bool UART_ReceiveByte_K230(uint8_t *data);

/** @brief 通过UART0发送字节到调试串口 */
void UART_SendByte_Debug(uint8_t data);

/** @brief 通过UART0发送字符串到调试串口 */
void UART_SendString_Debug(const char *str);

/** @brief 调试格式化输出 (基于sprintf) */
void UART_Printf_Debug(const char *fmt, ...);

/** @brief 清空K230接收缓冲区 */
void UART_FlushRx_K230(void);

#endif /* __UART_COMM_H__ */
