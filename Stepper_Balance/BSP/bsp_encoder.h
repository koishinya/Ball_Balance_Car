/**
 * ============================================================
 *  bsp_encoder.h - MS42CG 编码器读取 (AB + PWM绝对角 + Z)
 *
 *  硬件: MSPM0G3507 + MS42CG (MT6816 磁编码器)
 *
 *  ★★★ 编码器信号 (排线序 GND、Z、PWM、B、A、VCC) ★★★
 *    A/B : 1024线增量正交, 4倍频 → 4096 计数/圈
 *    PWM : 占空比 0~100% = 机械角度 0~360° (单圈绝对位置, 断电不丢)
 *    Z   : 每旋转 1 圈输出 1 脉冲 (机械零点)
 *    VCC : 必须 3.3V, 严禁 5V (烧引脚)
 *
 *  ★★★ SysConfig 引脚分配 ★★★
 *    A   = GPIO_ENC_AB.PHASE_A (PA13)   双边沿中断
 *    B   = GPIO_ENC_AB.PHASE_B (PA31)   双边沿中断
 *    PWM = CAPTURE_ENC (TIMG6 CCP0, PB2)  输入捕获测占空比/周期
 *    Z   = GPIO_ENC_Z.PHASE_Z (PB15)    双边沿中断
 *
 *  ★★★ 注意 ★★★
 *    MSPM0G3507 无硬件QEI → AB 用 GPIO 中断 + 软件查表解码 (复用小车motor.c思路)
 *    捕获参照 SDK 例程 timx_timer_mode_capture_duty_and_period (含TIMER_ERR_01手动重载)
 * ============================================================
 */

#ifndef __BSP_ENCODER_H__
#define __BSP_ENCODER_H__

#include <stdint.h>
#include <stdbool.h>

/* ============================================================
 *  编码器参数
 * ============================================================ */
#define ENCODER_LINES           1024    /* 物理线数 */
#define ENCODER_MULTIPLIER      4       /* 4倍频 */
#define ENCODER_RESOLUTION      (ENCODER_LINES * ENCODER_MULTIPLIER)  /* 4096 计数/圈 */
#define ENCODER_DEG_PER_COUNT   (360.0f / ENCODER_RESOLUTION)         /* 0.08789°/计数 */

/* 方向符号: 电机正转(DIR高)时编码器计数为负 → 取-1使正转=正角度
 * (闭环必须满足: 正步频 → 正角度, 否则正反馈失控) */
#define ENCODER_SIGN            -1

/* ============================================================
 *  函数声明
 * ============================================================ */

/**
 * @brief 编码器初始化
 *        清零AB/Z计数, 启动PWM捕获, 读取PWM绝对角作为角度基准
 * @note  需在使能中断后调用 (捕获ISR需运行以完成同步)
 */
void Encoder_Init(void);

/**
 * @brief AB正交解码 (在GROUP1 GPIO中断中调用)
 */
void Encoder_AB_Decode(void);

/**
 * @brief Z零点脉冲处理 (在GROUP1 GPIO中断中调用)
 */
void Encoder_Z_Update(void);

/**
 * @brief AB绝对计数 (4096计数/圈, 带方向, 手转正反增减)
 */
int32_t Encoder_GetCount(void);

/**
 * @brief 当前机械角度 (基于上电PWM绝对角 + AB增量, 单位度)
 * @note  可超过0~360 (多圈累计); 摆杆单圈小角度适用
 */
float Encoder_GetAngleDeg(void);

/**
 * @brief PWM占空比测量的单圈绝对角度 (0~360°, 单位度)
 * @note  未同步时返回 0
 */
float Encoder_GetPwmAbsAngleDeg(void);

/**
 * @brief Z圈数 (每圈+1)
 */
uint32_t Encoder_GetZCount(void);

/**
 * @brief 将当前位置设为零点 (摆杆水平=钢球中心时调用)
 */
void Encoder_SetZero(void);

#endif /* __BSP_ENCODER_H__ */
