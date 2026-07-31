/**
 * ============================================================
 *  bsp_stepper.h - 步进电机开环脉冲驱动 (适配 D36A + MS42CG)
 *
 *  硬件: MSPM0G3507 + D36A双路步进驱动 + MS42CG编码步进电机
 *
 *  ★★★ D36A 控制逻辑 ★★★
 *    ST : 步进脉冲, 上升沿有效, 每个脉冲走 1 细分步
 *    DIR: 方向, 高低电平切换旋转方向
 *    EN : 使能, 3.3V 高电平锁轴, 低电平休眠
 *
 *  ★★★ SysConfig 引脚分配 ★★★
 *    ST = PWM_STEP (TIMA1 CCP0, PA28)   每个PWM周期 = 1个上升沿 = 1步
 *    DIR = GPIO_STEP_CTRL.DIR (PB9)
 *    EN  = GPIO_STEP_CTRL.EN  (PB16)
 *
 *  ★★★ 细分参数 ★★★
 *    32细分: 200×32 = 6400 脉冲/圈, 0.05625°/步
 *    (D36A 拨码 MS1/2/3 = ON/OFF/ON, 改拨码必须断电)
 *
 *  ★★★ 步频范围 ★★★
 *    定时时钟 1.25MHz (80MHz/64), 16位LOAD → 约19Hz~625kHz
 *    本模块限幅 20Hz~5000Hz (摆杆应用足够)
 * ============================================================
 */

#ifndef __BSP_STEPPER_H__
#define __BSP_STEPPER_H__

#include <stdint.h>
#include <stdbool.h>

/* ============================================================
 *  细分与步数参数 (与 D36A 拨码强一致, 修改细分必须断电)
 * ============================================================ */
#define D36A_MICROSTEP          32                  // 32细分
#define D36A_STEPS_PER_REV      (200 * D36A_MICROSTEP)  // 6400 脉冲/圈
#define D36A_DEG_PER_STEP       (360.0f / D36A_STEPS_PER_REV)  // 0.05625°/步

/* ============================================================
 *  方向电平 (若正反转相反, 取反此宏)
 * ============================================================ */
#define STEPPER_DIR_FORWARD_LEVEL   1   // DIR=1 电平为正转

/* ============================================================
 *  步频限幅 (脉冲/秒)
 * ============================================================ */
#define STEPPER_RATE_MIN        20      // 下限 (留余量, 理论约19Hz)
#define STEPPER_RATE_MAX        5000    // 上限 (摆杆行程小, 足够)

/* ============================================================
 *  函数声明
 * ============================================================ */

/**
 * @brief 初始化步进控制
 *        EN=释放(低), DIR=默认, ST=低, PWM停止
 */
void Stepper_Init(void);

/**
 * @brief 电机使能控制
 * @param en true=锁轴(EN高), false=释放(EN低)
 */
void Stepper_Enable(bool en);

/**
 * @brief 设置旋转方向
 * @param forward true=正转, false=反转 (结合 STEPPER_DIR_FORWARD_LEVEL)
 */
void Stepper_SetDir(bool forward);

/**
 * @brief 连续速度控制 (第4步闭环速度环使用)
 * @param rate >0正转, <0反转, =0停止 (单位: 脉冲/秒)
 */
void Stepper_SetSpeed(int32_t rate);

/**
 * @brief 开环定步数运动 (第2步演示/调试)
 * @param steps >0正转, <0反转, 0=无动作; 绝对值为脉冲数
 * @param rate  步频 (脉冲/秒, 自动限幅到 STEPPER_RATE_MIN~MAX)
 */
void Stepper_MoveSteps(int32_t steps, uint32_t rate);

/**
 * @brief 停止 (停PWM + ST拉低, EN保持不变)
 */
void Stepper_Stop(void);

/**
 * @brief 查询状态
 * @return true=正在发脉冲
 */
bool Stepper_IsRunning(void);

/**
 * @brief 已发送脉冲总数
 */
int32_t Stepper_GetSentCount(void);

/**
 * @brief 定步数模式下剩余脉冲数 (连续模式下恒为0)
 */
int32_t Stepper_GetRemaining(void);

#endif /* __BSP_STEPPER_H__ */
