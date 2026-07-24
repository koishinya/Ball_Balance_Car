/**
 * ============================================================
 *  pid.c - PID控制器模块实现
 *  位置式PID, 带积分分离和抗积分饱和
 * ============================================================
 */

#include "pid.h"
#include <stdlib.h>  // for abs()

/* ============================================================
 *  初始化PID控制器
 * ============================================================ */
void PID_Init(pid_ctrl_t *pid,
              float kp, float ki, float kd,
              float int_lim, float out_lim)
{
    if (pid == NULL) return;

    /* PID参数 */
    pid->Kp = kp;
    pid->Ki = ki;
    pid->Kd = kd;

    /* 限幅 */
    pid->integral_limit = int_lim;
    pid->output_limit   = out_lim;

    /* 目标范围 (默认最大值) */
    pid->target_min = -out_lim;
    pid->target_max =  out_lim;

    /* 清零状态 */
    pid->integral    = 0.0f;
    pid->prev_error  = 0.0f;
    pid->output      = 0.0f;
}

/* ============================================================
 *  设置目标值范围
 * ============================================================ */
void PID_SetTargetRange(pid_ctrl_t *pid, float min, float max)
{
    if (pid == NULL) return;
    pid->target_min = min;
    pid->target_max = max;
}

/* ============================================================
 *  复位PID
 * ============================================================ */
void PID_Reset(pid_ctrl_t *pid)
{
    if (pid == NULL) return;
    pid->integral   = 0.0f;
    pid->prev_error = 0.0f;
    pid->output     = 0.0f;
}

/* ============================================================
 *  PID计算 (位置式PID)
 *
 *  error = target - actual
 *  integral += error * Ki  (带积分限幅)
 *  derivative = (error - prev_error) * Kd
 *  output = error * Kp + integral + derivative
 *  output限幅后返回
 * ============================================================ */
int16_t PID_Compute(pid_ctrl_t *pid, float target, float actual)
{
    if (pid == NULL) return 0;

    /* ---- 1. 计算误差 ---- */
    float error = target - actual;

    /* ---- 2. 积分分离 (可选) ---- */
    /* 当误差较大时, 不进行积分, 防止积分饱和导致超调 */
    float abs_error = (error > 0) ? error : -error;
    float int_limit_threshold = pid->output_limit * 0.8f;  // 误差>80%输出限幅时分离

    if (abs_error < int_limit_threshold)
    {
        /* 误差较小, 正常积分 */
        pid->integral += error * pid->Ki;

        /* 积分限幅 (抗积分饱和) */
        if (pid->integral >  pid->integral_limit) pid->integral =  pid->integral_limit;
        if (pid->integral < -pid->integral_limit) pid->integral = -pid->integral_limit;
    }
    else
    {
        /* 误差较大, 积分分离: 不清零积分, 但不再累加 */
        /* 或者可以选择清零: pid->integral = 0; */
    }

    /* ---- 3. 微分项 ---- */
    float derivative = (error - pid->prev_error) * pid->Kd;

    /* ---- 4. 计算输出 ---- */
    float output = error * pid->Kp + pid->integral + derivative;

    /* ---- 5. 输出限幅 ---- */
    if (output >  pid->output_limit) output =  pid->output_limit;
    if (output < -pid->output_limit) output = -pid->output_limit;

    /* ---- 6. 保存状态 ---- */
    pid->prev_error = error;
    pid->output     = output;

    /* ---- 7. 返回整型PWM值 ---- */
    return (int16_t)output;
}

/* ============================================================
 *  设置/修改PID参数 (在线调参)
 * ============================================================ */
void PID_SetParam(pid_ctrl_t *pid, float kp, float ki, float kd)
{
    if (pid == NULL) return;
    pid->Kp = kp;
    pid->Ki = ki;
    pid->Kd = kd;
}
