/**
 * ============================================================
 *  pid.h - 位置式PID控制器
 *
 *  特点: 积分分离 + 抗积分饱和(积分限幅) + 输出限幅
 *  返回 float (步频/PWM等连续控制量)
 * ============================================================
 */

#ifndef __PID_H__
#define __PID_H__

/* ============================================================
 *  PID控制器结构体
 * ============================================================ */
typedef struct {
    float Kp;               /* 比例系数 */
    float Ki;               /* 积分系数 */
    float Kd;               /* 微分系数 */

    float integral_limit;   /* 积分限幅 (抗积分饱和) */
    float output_limit;     /* 输出限幅 */

    float integral;         /* 积分累加值 */
    float prev_error;       /* 上一次误差 (微分项) */
    float output;           /* 输出值 */
} pid_ctrl_t;

/* ============================================================
 *  函数声明
 * ============================================================ */

/**
 * @brief 初始化PID
 * @param pid      控制器指针
 * @param kp,ki,kd PID系数
 * @param int_lim  积分限幅
 * @param out_lim  输出限幅
 */
void PID_Init(pid_ctrl_t *pid,
              float kp, float ki, float kd,
              float int_lim, float out_lim);

/**
 * @brief PID计算 (位置式)
 * @param pid    控制器指针
 * @param target 目标值
 * @param actual 实际值
 * @return 输出值 (限幅后)
 */
float PID_Compute(pid_ctrl_t *pid, float target, float actual);

#endif /* __PID_H__ */
