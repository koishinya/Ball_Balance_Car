/**
 * ============================================================
 *  pid.h - PID控制器模块
 *  功能: 增量式/位置式PID计算, 用于电机速度闭环
 *  特点: 带输出限幅, 积分分离, 抗积分饱和
 * ============================================================
 */

#ifndef __PID_H__
#define __PID_H__

#include <stdint.h>

/* ============================================================
 *  PID控制器结构体
 * ============================================================ */
typedef struct {
    /* PID参数 */
    float Kp;               // 比例系数
    float Ki;               // 积分系数
    float Kd;               // 微分系数

    /* 限幅 */
    float integral_limit;   // 积分限幅 (防止积分饱和)
    float output_limit;     // 输出限幅

    /* 目标值范围 */
    float target_min;       // 目标值最小值
    float target_max;       // 目标值最大值

    /* 中间状态 */
    float integral;         // 积分累加值
    float prev_error;       // 上一次误差 (用于微分项)

    /* 输出 */
    float output;           // PID计算输出值
} pid_ctrl_t;

/* ============================================================
 *  函数声明
 * ============================================================ */

/**
 * @brief  初始化PID控制器
 * @param  pid    : PID控制器结构体指针
 * @param  kp     : 比例系数
 * @param  ki     : 积分系数
 * @param  kd     : 微分系数
 * @param  int_lim: 积分限幅值
 * @param  out_lim: 输出限幅值
 */
void PID_Init(pid_ctrl_t *pid,
              float kp, float ki, float kd,
              float int_lim, float out_lim);

/**
 * @brief  设置PID目标值范围
 * @param  pid : PID控制器结构体指针
 * @param  min : 目标值最小值
 * @param  max : 目标值最大值
 */
void PID_SetTargetRange(pid_ctrl_t *pid, float min, float max);

/**
 * @brief  复位PID (清零积分项和上次误差)
 * @param  pid : PID控制器结构体指针
 */
void PID_Reset(pid_ctrl_t *pid);

/**
 * @brief  PID计算 (位置式PID)
 * @param  pid    : PID控制器结构体指针
 * @param  target : 目标值 (期望速度)
 * @param  actual : 实际值 (当前速度)
 * @return int16_t: PID输出值 (PWM占空比/控制量)
 *
 * @note  计算公式:
 *         error = target - actual
 *         integral += error * Ki
 *         derivative = (error - prev_error) * Kd
 *         output = error * Kp + integral + derivative
 */
int16_t PID_Compute(pid_ctrl_t *pid, float target, float actual);

/**
 * @brief  设置/修改PID参数 (在线调参用)
 * @param  pid : PID控制器结构体指针
 * @param  kp  : 新的比例系数
 * @param  ki  : 新的积分系数
 * @param  kd  : 新的微分系数
 */
void PID_SetParam(pid_ctrl_t *pid, float kp, float ki, float kd);

#endif /* __PID_H__ */
