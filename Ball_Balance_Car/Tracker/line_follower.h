/**
 * ============================================================
 *  line_follower.h - 黑线循迹控制器
 *
 *  功能:
 *    1. 巡线PID: 线位置误差 → 左右轮差分速度
 *    2. 速度规划: 弯道减速 + A点逼近减速
 *    3. 里程计: 编码器追踪行驶距离
 *
 *  控制架构 (串级PID):
 *    外环: 巡线PID (20ms)  → 输出差分速度
 *    内环: 速度PID (100ms) → 输出PWM (复用Modules/pid.c)
 * ============================================================
 */

#ifndef __LINE_FOLLOWER_H__
#define __LINE_FOLLOWER_H__

#include <stdint.h>
#include <stdbool.h>

/* ============================================================
 *  速度常量 (编码器脉冲数/100ms)
 *
 *  基于赛道参数 (6.14m一圈, 目标18s):
 *    SPEED_CRUISE   650 → 0.490 m/s (直道)
 *    SPEED_SLOW     350 → 0.264 m/s (弯道)
 *    SPEED_APPROACH 150 → 0.113 m/s (最后10cm逼近A点)
 * ============================================================ */
#define SPEED_CRUISE        650
#define SPEED_SLOW          350
#define SPEED_APPROACH      150

/* ============================================================
 *  巡线PID参数 (初始值, 需实测调参)
 * ============================================================ */
#define LINE_KP             1.5f
#define LINE_KI             0.01f
#define LINE_KD             0.5f
#define LINE_INT_LIMIT      100.0f
#define LINE_OUTPUT_LIMIT   600.0f

/* ============================================================
 *  里程计参数
 *
 *  编码器: 2000脉冲/转 (= 500PPR × 4倍频)
 *  轮径: 48mm
 *  每脉冲距离 = 48 × π / 2000 = 0.0754 mm
 * ============================================================ */
#define DIST_PER_PULSE_MM   0.0754f
#define LAP_DISTANCE_MM     6140.0f     // 一圈总长 (实测修正)
#define AB_DISTANCE_MM      1500.0f     // A→B直道 (任务3用)
#define STOP_MARGIN_MM      50.0f       // 超距强制停车余量

/* ============================================================
 *  弯道检测阈值
 *
 *  line_pos 放大100倍:
 *     |pos| < 80  (0.8)   → 直道
 *     |pos| < 200 (2.0)   → 中弯
 *     |pos| ≥ 200 (2.0)   → 急弯
 * ============================================================ */
#define CURVE_STRAIGHT      80
#define CURVE_MEDIUM        200

/* ============================================================
 *  函数声明
 * ============================================================ */

/**
 * @brief 初始化巡线控制器 (PID + 里程计)
 */
void LineFollower_Init(void);

/**
 * @brief 巡线控制主函数 (每20ms调用一次)
 *
 * @param line_pos   线位置 (来自LineSensor_GetPosition, ×100定点)
 * @param raw        原始传感器值 (来自LineSensor_GetRaw)
 * @param distance_mm 当前里程计距离 (来自Odometer_GetDistanceMM)
 */
void LineFollower_Control(int16_t line_pos, uint8_t raw, float distance_mm);

/**
 * @brief 获取当前的base_speed
 * @return 速度值 (脉冲/100ms)
 */
int16_t LineFollower_GetBaseSpeed(void);

/**
 * @brief 设置目标距离 (用于任务2/3切换)
 * @param dist_mm  目标距离 (mm)
 */
void LineFollower_SetTargetDistance(float dist_mm);

/**
 * @brief 获取目标距离
 * @return float 目标距离 (mm)
 */
float LineFollower_GetTargetDistance(void);

/* ============================================================
 *  里程计接口
 * ============================================================ */

/**
 * @brief 重置里程计 (清零行驶距离)
 */
void Odometer_Reset(void);

/**
 * @brief 更新里程计 (每100ms在速度PID前调用)
 */
void Odometer_Update(void);

/**
 * @brief 获取当前行驶距离 (mm)
 * @return float
 */
float Odometer_GetDistanceMM(void);

/**
 * @brief 获取行驶距离与目标距离的比值
 * @return float (0.0 ~ 1.0+)
 */
float Odometer_GetProgress(void);

#endif /* __LINE_FOLLOWER_H__ */
