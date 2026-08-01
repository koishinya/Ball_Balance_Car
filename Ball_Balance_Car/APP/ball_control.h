/**
 * ============================================================
 *  ball_control.h - 摆球位置控制 (外环)
 *
 *  功能: 球位置 x(mm) → 摆杆目标角 θ_cmd(度) → 内环(闭环角度伺服)
 *
 *  控制链:
 *    K230 UART / B命令 → BallCtrl_SetBallPos(x)
 *       → 来帧即算 (用真实时间间隔估速, 适配20Hz抖动帧率):
 *          vel = (x - x_prev)/dt   (一阶低通滤波)
 *          θ_cmd = Kp*(x_target - x) - Kd*vel   (PD, 限幅±theta_max)
 *          CL_SetTargetAngle(θ_cmd)        (串级送内环)
 *
 *  参数说明 (初值, 需实测调参):
 *    Kp: 球位误差→倾角比例 (约0.2°/mm)
 *    Kd: 球速阻尼 (抑制过冲/震荡)
 * ============================================================
 */

#ifndef __BALL_CONTROL_H__
#define __BALL_CONTROL_H__

#include <stdint.h>
#include <stdbool.h>

/* ============================================================
 *  外环参数
 * ============================================================ */
#define BALL_KP          0.2f     /* °/mm 比例 (50mm误差→10°) */
#define BALL_KD          0.02f    /* °·s/mm 球速阻尼 (原始值) */
#define BALL_THETA_MAX   9.0f     /* 摆杆角限幅 (度) - 机械行程~10°留余量 */
#define BALL_VEL_FILTER  0.4f     /* 速度低通系数 (新值权重, 抑制帧率抖动) */

/* 球控制方向: 正θ_cmd应让球往+x滚. 若实测反了(球跑向反方向), 改 -1 */
#define BALL_SIGN        (-1.0f)

/* ============================================================
 *  函数声明
 * ============================================================ */

/**
 * @brief 外环初始化 (目标0, 禁用)
 */
void BallCtrl_Init(void);

/**
 * @brief 设置球目标位置 (启用外环)
 * @param x_mm 目标位置 (mm, 摆杆中心=0)
 */
void BallCtrl_SetTarget(float x_mm);

/**
 * @brief 关闭外环 (停止摆球控制)
 * @note  用于 M/D 命令, 防止外环继续喂内环命令
 */
void BallCtrl_Disable(void);

/**
 * @brief 喂入实测球位置 (K230 UART / B命令)
 *        来帧即算: 用真实时间间隔估速并更新摆杆角命令
 * @param x_mm 球位置 (mm)
 */
void BallCtrl_SetBallPos(float x_mm);

/**
 * @brief 查询
 */
float BallCtrl_GetThetaCmd(void);  /* 摆杆目标角 (度) */
float BallCtrl_GetBallPos(void);   /* 当前球位 (mm) */
float BallCtrl_GetTarget(void);    /* 目标球位 (mm) */
float BallCtrl_GetVel(void);       /* 估算球速 (mm/s) */
bool  BallCtrl_IsEnabled(void);    /* 外环是否启用 */

#endif /* __BALL_CONTROL_H__ */
