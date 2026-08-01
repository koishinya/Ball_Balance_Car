/**
 * ============================================================
 *  app_closed_loop.h - 步进电机闭环角度伺服 (摆杆内环核心)
 *
 *  功能: 目标角 → 编码器反馈 → 角度PID → 步频 → 梯形限速 → D36A
 *
 *  控制周期: 2ms (在TIMG7 1ms节拍中每2次调用CL_Update)
 *  反馈:     Encoder_GetAngleDeg() (摆杆水平=0°, 由Z命令校准)
 *  执行:     Stepper_SetSpeed() (连续速度模式, 内部按符号切方向)
 *
 *  关键设计:
 *    - 死区防极限环 (编码器0.088°/计数, 死区≥2计数)
 *    - 梯形限速防脉冲突变冲击钢球
 *    - 角度限幅防顶到机械限位损坏电机
 *    - 到位后停脉冲, EN保持锁轴
 * ============================================================
 */

#ifndef __APP_CLOSED_LOOP_H__
#define __APP_CLOSED_LOOP_H__

#include <stdint.h>
#include <stdbool.h>

/* ============================================================
 *  闭环参数 (初值, 需实测调参)
 * ============================================================ */
#define CL_ANGLE_LIMIT_DEG   9.0f     /* 角度限幅 (±度), 机械行程~10°留余量 */
#define CL_DEADBAND_DEG      0.2f     /* 死区 (度), 防极限环 */
#define CL_RATE_MAX          2000.0f  /* 最大步频 (pps) */

#define CL_ACCEL_PER_TICK    25.0f    /* 梯形: 每控制周期(2ms)步频最大变化 */

#define CL_KP                200.0f   /* 角度PID参数 */
#define CL_KI                8.0f
#define CL_KD                100.0f
#define CL_INT_LIMIT         800.0f
#define CL_OUT_LIMIT         2000.0f

/* ============================================================
 *  函数声明
 * ============================================================ */

/**
 * @brief 闭环初始化 (清零PID/目标, 停止电机)
 */
void CL_Init(void);

/**
 * @brief 闭环控制周期函数 (2ms调用一次)
 */
void CL_Update(void);

/**
 * @brief 设置目标角度 (外部入口: 串口/摆球PID)
 * @param deg 目标角度 (度, 相对零点), 自动限幅
 */
void CL_SetTargetAngle(float deg);

/**
 * @brief 关闭内环闭环 (停脉冲, 停止跟踪)
 * @note  用于 M/D 命令, 防止闭环自动重新锁轴/覆盖开环
 */
void CL_Disable(void);

/**
 * @brief 查询状态
 */
float CL_GetTargetAngle(void);   /* 目标角 (度) */
float CL_GetAngle(void);         /* 当前角 (度) */
float CL_GetError(void);         /* 角度误差 (度) */
bool  CL_IsSettled(void);        /* 是否到位 (|误差|<死区) */

#endif /* __APP_CLOSED_LOOP_H__ */
