/**
 * ============================================================
 *  app_cmd.c - 串口命令实现
 *
 *  串口: UART0 backchannel, 行缓冲, '\r'或'\n'结束
 * ============================================================
 */

#include "app_cmd.h"
#include "ti_msp_dl_config.h"
#include "Comm/uart_comm.h"
#include "BSP/bsp_stepper.h"
#include "BSP/bsp_encoder.h"
#include "APP/app_closed_loop.h"
#include "APP/ball_control.h"
#include <stdio.h>

/* ============================================================
 *  命令缓冲
 * ============================================================ */
static char    g_cmd_buf[32];
static uint8_t g_cmd_len = 0;

/* ============================================================
 *  设零点 (串口Z / 按键S2 共用)
 * ============================================================ */
static void CMD_DoZero(void)
{
    Encoder_SetZero();
    CL_Init();
    UART_SendStr("[CL] Zero set (current = 0 deg)\r\n");
}

/* ============================================================
 *  行命令解析
 * ============================================================ */
static void ProcessLine(void)
{
    if (g_cmd_buf[0] == 'A' || g_cmd_buf[0] == 'a')
    {
        int deg = 0;
        if (sscanf(g_cmd_buf + 1, "%d", &deg) == 1)
        {
            UART_Printf("[CL] Target %d deg\r\n", deg);
            CL_SetTargetAngle((float)deg);
        }
        else
        {
            UART_SendStr("[CL] Usage: A <deg>\r\n");
        }
    }
    else if (g_cmd_buf[0] == 'T' || g_cmd_buf[0] == 't')
    {
        int x = 0;
        if (sscanf(g_cmd_buf + 1, "%d", &x) == 1)
        {
            UART_Printf("[BALL] Target %d mm\r\n", x);
            BallCtrl_SetTarget((float)x);
        }
        else
        {
            UART_SendStr("[BALL] Usage: T <mm>\r\n");
        }
    }
    else if (g_cmd_buf[0] == 'B' || g_cmd_buf[0] == 'b')
    {
        int x = 0;
        if (sscanf(g_cmd_buf + 1, "%d", &x) == 1)
        {
            UART_Printf("[BALL] Ball pos %d mm (sim)\r\n", x);
            BallCtrl_SetBallPos((float)x);
        }
        else
        {
            UART_SendStr("[BALL] Usage: B <mm>\r\n");
        }
    }
    else if (g_cmd_buf[0] == 'P' || g_cmd_buf[0] == 'p')
    {
        int ms = 0;
        if (sscanf(g_cmd_buf + 1, "%d", &ms) == 1 && ms >= 20)
        {
            Sys_SetPrintInterval((uint16_t)ms);
            UART_Printf("[CMD] print interval = %d ms\r\n", ms);
        }
        else
        {
            UART_SendStr("[CMD] Usage: P <ms> (>=20)\r\n");
        }
    }
    else if (g_cmd_buf[0] == 'M' || g_cmd_buf[0] == 'm')
    {
        int n = 0, rate = 0;
        if (sscanf(g_cmd_buf + 1, "%d %d", &n, &rate) == 2)
        {
            /* 先关内环/外环, 防止闭环覆盖开环运动 */
            CL_Disable();
            BallCtrl_Disable();
            UART_Printf("[STEP] Move %d steps @ %d pps\r\n", n, rate);
            Stepper_MoveSteps((int32_t)n, (uint32_t)rate);
        }
        else
        {
            UART_SendStr("[STEP] Usage: M <n> <rate>\r\n");
        }
    }
    else if (g_cmd_buf[0] == 'Z' || g_cmd_buf[0] == 'z')
    {
        CMD_DoZero();
    }
    else if (g_cmd_buf[0] == 'X' || g_cmd_buf[0] == 'x')
    {
        Stepper_Stop();
        UART_SendStr("[STEP] Stopped\r\n");
    }
    else if (g_cmd_buf[0] == 'D' || g_cmd_buf[0] == 'd')
    {
        /* 先关内环/外环, 防止下一拍闭环重新锁轴 */
        CL_Disable();
        BallCtrl_Disable();
        Stepper_Stop();
        Stepper_Enable(false);
        UART_SendStr("[STEP] Motor released (unlocked)\r\n");
    }
    else if (g_cmd_buf[0] == 'E' || g_cmd_buf[0] == 'e')
    {
        UART_Printf("[ENC] cnt=%d ang_x10=%d pwm_x10=%d\r\n",
                    Encoder_GetCount(),
                    (int)(Encoder_GetAngleDeg() * 10.0f),
                    (int)(Encoder_GetPwmAbsAngleDeg() * 10.0f));
    }
    else if (g_cmd_buf[0] == 'S' || g_cmd_buf[0] == 's')
    {
        UART_Printf("[CL] t=%d ang_x10=%d err_x10=%d sett=%d | [STEP] run=%d sent=%d | [BALL] t=%d x=%d v=%d th_x10=%d\r\n",
                    (int)CL_GetTargetAngle(),
                    (int)(CL_GetAngle() * 10.0f),
                    (int)(CL_GetError() * 10.0f),
                    CL_IsSettled(),
                    Stepper_IsRunning(),
                    Stepper_GetSentCount(),
                    (int)BallCtrl_GetTarget(),
                    (int)BallCtrl_GetBallPos(),
                    (int)BallCtrl_GetVel(),
                    (int)(BallCtrl_GetThetaCmd() * 10.0f));
    }
    else if (g_cmd_buf[0] == 'H' || g_cmd_buf[0] == 'h')
    {
        UART_SendStr("  A <deg>       servo to angle\r\n");
        UART_SendStr("  T <mm>        ball target pos\r\n");
        UART_SendStr("  B <mm>        ball pos (sim K230)\r\n");
        UART_SendStr("  Z             set current as 0 deg\r\n");
        UART_SendStr("  M <n> <rate>  open-loop n steps\r\n");
        UART_SendStr("  P <ms>        print interval (>=20)\r\n");
        UART_SendStr("  X             stop\r\n");
        UART_SendStr("  D             release motor\r\n");
        UART_SendStr("  E             read encoder\r\n");
        UART_SendStr("  S             status\r\n");
        UART_SendStr("  S2 button     set zero\r\n");
    }
    else
    {
        UART_SendStr("[CMD] Unknown (?)\r\n");
    }
}

/* ============================================================
 *  轮询UART (主循环调用)
 * ============================================================ */
void CMD_Poll(void)
{
    uint8_t c;
    while (DL_UART_Main_receiveDataCheck(UART_0_INST, &c))
    {
        if (c == '\r' || c == '\n')
        {
            if (g_cmd_len > 0)
            {
                g_cmd_buf[g_cmd_len] = '\0';
                ProcessLine();
                g_cmd_len = 0;
            }
        }
        else if (g_cmd_len < (sizeof(g_cmd_buf) - 1))
        {
            g_cmd_buf[g_cmd_len++] = (char)c;
        }
    }
}

void CMD_Init(void)
{
    g_cmd_len = 0;
}
