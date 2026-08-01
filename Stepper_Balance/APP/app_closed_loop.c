/**
 * ============================================================
 *  app_closed_loop.c - 步进电机闭环角度伺服实现
 *
 *  控制周期(2ms):
 *    actual = Encoder_GetAngleDeg()
 *    error  = target - actual
 *    若 |error| < 死区 → Stepper_Stop() (停脉冲, EN保持锁轴)
 *    否则:
 *      target_rate = 角度PID(target, actual)   (输出=步频pps)
 *      梯形限速: g_rate 以 ACCEL_PER_TICK 逼近 target_rate
 *      Stepper_SetSpeed(g_rate)
 * ============================================================
 */

#include "app_closed_loop.h"
#include "BSP/bsp_encoder.h"
#include "BSP/bsp_stepper.h"
#include "Modules/pid.h"

/* ============================================================
 *  内部状态
 * ============================================================ */
static pid_ctrl_t g_cl_pid;
/* volatile: g_target_angle/g_enabled 由K230中断(外环)写入, 主循环读取 */
static volatile float g_target_angle = 0.0f;   /* 目标角 (度) */
static float g_rate         = 0.0f;   /* 当前命令步频 (pps), 仅主循环用 */
static volatile bool  g_enabled      = false;

/* ============================================================
 *  初始化
 * ============================================================ */
void CL_Init(void)
{
    PID_Init(&g_cl_pid, CL_KP, CL_KI, CL_KD, CL_INT_LIMIT, CL_OUT_LIMIT);
    g_target_angle = 0.0f;
    g_rate         = 0.0f;
    g_enabled      = false;
    Stepper_Stop();
}

/* ============================================================
 *  设置目标角 (带限幅)
 * ============================================================ */
void CL_SetTargetAngle(float deg)
{
    if (deg >  CL_ANGLE_LIMIT_DEG) deg =  CL_ANGLE_LIMIT_DEG;
    if (deg < -CL_ANGLE_LIMIT_DEG) deg = -CL_ANGLE_LIMIT_DEG;

    g_target_angle = deg;
    g_enabled      = true;
}

/* ============================================================
 *  关闭内环 (M/D命令用)
 * ============================================================ */
void CL_Disable(void)
{
    g_enabled = false;
    g_rate    = 0.0f;
    Stepper_Stop();
}

/* ============================================================
 *  闭环控制周期函数 (2ms)
 * ============================================================ */
void CL_Update(void)
{
    if (!g_enabled) return;

    float actual = Encoder_GetAngleDeg();
    float error  = g_target_angle - actual;

    /* 死区: 到位 → 停脉冲, 保持锁轴 */
    if ((error > -CL_DEADBAND_DEG) && (error < CL_DEADBAND_DEG))
    {
        if (g_rate != 0.0f)
        {
            Stepper_Stop();
            g_rate = 0.0f;
        }
        return;
    }

    /* 角度PID → 目标步频 */
    float target_rate = PID_Compute(&g_cl_pid, g_target_angle, actual);
    if (target_rate >  CL_RATE_MAX) target_rate =  CL_RATE_MAX;
    if (target_rate < -CL_RATE_MAX) target_rate = -CL_RATE_MAX;

    /* 梯形限速: 步频以 ACCEL 斜率逼近目标, 防冲击 */
    float diff = target_rate - g_rate;
    if (diff >  CL_ACCEL_PER_TICK) diff =  CL_ACCEL_PER_TICK;
    if (diff < -CL_ACCEL_PER_TICK) diff = -CL_ACCEL_PER_TICK;
    g_rate += diff;

    Stepper_SetSpeed((int32_t)g_rate);
}

/* ============================================================
 *  查询
 * ============================================================ */
float CL_GetTargetAngle(void)
{
    return g_target_angle;
}

float CL_GetAngle(void)
{
    return Encoder_GetAngleDeg();
}

float CL_GetError(void)
{
    return g_target_angle - Encoder_GetAngleDeg();
}

bool CL_IsSettled(void)
{
    float e = g_target_angle - Encoder_GetAngleDeg();
    return (e > -CL_DEADBAND_DEG) && (e < CL_DEADBAND_DEG);
}
