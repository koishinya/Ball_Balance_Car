/**
 * ============================================================
 *  pid.c - 位置式PID实现
 *
 *  error = target - actual
 *  integral += error * Ki   (带积分分离与限幅)
 *  derivative = (error - prev_error) * Kd
 *  output = error*Kp + integral + derivative   (限幅)
 * ============================================================
 */

#include "pid.h"

/* ============================================================
 *  初始化
 * ============================================================ */
void PID_Init(pid_ctrl_t *pid,
              float kp, float ki, float kd,
              float int_lim, float out_lim)
{
    if (pid == 0) return;

    pid->Kp = kp;
    pid->Ki = ki;
    pid->Kd = kd;
    pid->integral_limit = int_lim;
    pid->output_limit   = out_lim;

    pid->integral   = 0.0f;
    pid->prev_error = 0.0f;
    pid->output     = 0.0f;
}

/* ============================================================
 *  PID计算
 * ============================================================ */
float PID_Compute(pid_ctrl_t *pid, float target, float actual)
{
    if (pid == 0) return 0.0f;

    /* 1. 误差 */
    float error = target - actual;
    float abs_error = (error > 0) ? error : -error;

    /* 2. 积分分离: 误差大时不累加积分, 防止饱和超调 */
    if (abs_error < (pid->output_limit * 0.8f))
    {
        pid->integral += error * pid->Ki;

        /* 积分限幅 */
        if (pid->integral >  pid->integral_limit) pid->integral =  pid->integral_limit;
        if (pid->integral < -pid->integral_limit) pid->integral = -pid->integral_limit;
    }

    /* 3. 微分项 */
    float derivative = (error - pid->prev_error) * pid->Kd;

    /* 4. 输出 */
    float output = error * pid->Kp + pid->integral + derivative;

    /* 5. 输出限幅 */
    if (output >  pid->output_limit) output =  pid->output_limit;
    if (output < -pid->output_limit) output = -pid->output_limit;

    /* 6. 保存状态 */
    pid->prev_error = error;
    pid->output     = output;

    return output;
}
