/**
 * ============================================================
 *  motor.h - 电机驱动模块 (适配AT8236)
 *  
 *  硬件: MSPM0G3507 + AT8236 × 2 + HG310霍尔编码器(500PPR)
 *  
 *  ★★★ AT8236控制逻辑 (双PWM模式, 不需要方向GPIO) ★★★
 *  ┌─────────┬─────────┬──────────┐
 *  │ IN1(PWM)│ IN2(PWM)│ 电机状态  │
 *  ├─────────┼─────────┼──────────┤
 *  │ PWM     │ 0       │ 正转     │
 *  │ 0       │ PWM     │ 反转     │
 *  │ 1       │ 1       │ 刹车     │
 *  │ 0       │ 0       │ 滑行     │
 *  └─────────┴─────────┴──────────┘
 *  
 *  ★★★ 引脚分配 (来自SysConfig) ★★★
 *  ┌─────────────────────┬────────┬──────────────────┐
 *  │ 功能                │ 引脚   │ SysConfig名称    │
 *  ├─────────────────────┼────────┼──────────────────┤
 *  │ 左电机 IN1 (PWM)    │ PA8    │ PWM_MOTOR_C0    │
 *  │ 左电机 IN2 (PWM)    │ PA22   │ PWM_MOTOR_C1    │
 *  │ 右电机 IN1 (PWM)    │ PA15   │ PWM_MOTOR_C2    │
 *  │ 右电机 IN2 (PWM)    │ PA12   │ PWM_MOTOR_C3    │
 *  ├─────────────────────┼────────┼──────────────────┤
 *  │ 左编码器 A相        │ PB19   │ ENCODER_LEFT    │
 *  │ 左编码器 B相        │ PB18   │ ENCODER_LEFT    │
 *  │ 右编码器 A相        │ PA24   │ ENCODER_RIGHT   │
 *  │ 右编码器 B相        │ PA17   │ ENCODER_RIGHT   │
 *  └─────────────────────┴────────┴──────────────────┘
 * ============================================================
 */

#ifndef __MOTOR_H__
#define __MOTOR_H__

#include <stdint.h>
#include <stdbool.h>

/* ============================================================
 *  PWM参数
 * ============================================================ */
#define PWM_PERIOD             8000    // PWM周期 (与SysConfig timerCount=8000保持一致)
#define PWM_FREQ_HZ            10000   // 10kHz (80MHz / (3999+1) / 2)

/* ============================================================
 *  编码器参数
 * ============================================================ */
#define ENCODER_PPR            500     // 物理线数
#define ENCODER_MULTIPLIER     2       // 2倍频 (仅A相双边沿中断)
#define ENCODER_RESOLUTION     (ENCODER_PPR * ENCODER_MULTIPLIER)  // 2000计数/转

#define WHEEL_DIAMETER_MM      48      // 轮径
#define WHEEL_CIRCUMFERENCE_MM (WHEEL_DIAMETER_MM * 3.14159f)
#define DISTANCE_PER_COUNT     (WHEEL_CIRCUMFERENCE_MM / ENCODER_RESOLUTION)

/* ============================================================
 *  转弯参数
 * ============================================================ */
#define WHEEL_TREAD_MM         120

/* ============================================================
 *  函数声明
 * ============================================================ */

/* ---- 电机控制 ---- */
void Motor_SetSpeed(int16_t left_speed, int16_t right_speed);
void Motor_Brake(void);
void Motor_Coast(void);

/* ---- 编码器 ---- */
void Encoder_Init(void);
int16_t Encoder_GetCountLeft(void);
int16_t Encoder_GetCountRight(void);
int32_t Encoder_GetAbsCountLeft(void);
int32_t Encoder_GetAbsCountRight(void);

/* ---- 编码器中断解码 (在GPIO中断中调用) ---- */
void Encoder_Left_Decode(void);
void Encoder_Right_Decode(void);

/* ---- 里程计 ---- */
void Motor_ResetOdometer(void);

#endif /* __MOTOR_H__ */
