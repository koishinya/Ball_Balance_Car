/**
 * ============================================================
 *  uart_k230.c - K230 视觉串口接收实现
 *
 *  UART3 RX (PA25) 中断接收 → 行缓冲 → 解析 "x=<mm>" → BallCtrl_SetBallPos
 *
 *  参照小车 UART_LINE_SENSOR 的 RX FIFO 处理模式:
 *    - 溢出中断 → 清行缓冲重新同步
 *    - FIFO 非空 → 逐个字节收, '\n'/'\r' 结束一行
 * ============================================================
 */

#include "uart_k230.h"
#include "ti_msp_dl_config.h"
#include "APP/ball_control.h"
#include <stdio.h>

/* ============================================================
 *  行缓冲
 * ============================================================ */
static char    g_line[32];
static uint8_t g_len = 0;

/* ============================================================
 *  解析一行: 兼容 "x=<数字>" 与 "<数字>"
 * ============================================================ */
static void ParseBallLine(const char *line)
{
    const char *p = line;

    /* 跳过前导空白 */
    while (*p == ' ' || *p == '\t') p++;

    /* 若含 "x=" 前缀则跳过 */
    if ((*p == 'x' || *p == 'X') && (p[1] == '='))
    {
        p += 2;
    }

    int val = 0;
    if (sscanf(p, "%d", &val) == 1)
    {
        BallCtrl_SetBallPos((float)val);
    }
}

/* ============================================================
 *  UART3 中断 - K230 数据接收
 * ============================================================ */
void UART3_IRQHandler(void)
{
    /* 溢出处理 (防解析失同步) */
    uint32_t status = DL_UART_getEnabledInterruptStatus(
        UART_K230_INST, DL_UART_INTERRUPT_OVERRUN_ERROR);
    if ((status & DL_UART_INTERRUPT_OVERRUN_ERROR) != 0U)
    {
        g_len = 0;
        DL_UART_clearInterruptStatus(UART_K230_INST,
                                     DL_UART_INTERRUPT_OVERRUN_ERROR);
    }

    /* 逐字节收FIFO */
    while (!DL_UART_isRXFIFOEmpty(UART_K230_INST))
    {
        char c = (char)DL_UART_receiveData(UART_K230_INST);

        if (c == '\n' || c == '\r')
        {
            if (g_len > 0)
            {
                g_line[g_len] = '\0';
                g_len = 0;
                ParseBallLine(g_line);
            }
        }
        else if (g_len < (sizeof(g_line) - 1))
        {
            g_line[g_len++] = c;
        }
    }
}

/* ============================================================
 *  初始化 (UART3 由 SYSCFG_DL_init 配置, 这里清缓冲)
 * ============================================================ */
void K230_UART_Init(void)
{
    g_len = 0;
}
