/**
 * ============================================================
 *  line_follower.c - 黑线循迹控制器实现
 *
 *  串级PID控制:
 *    外环 (巡线PID): 线位置误差 → 差分速度 (20ms)
 *    内环 (速度PID): 目标速度 → PWM (100ms, 复用pid.c)
 *
 *  里程计:
 *    基于编码器绝对计数的行驶距离追踪。
 *    左右轮平均: delta = (left_delta + right_delta) / 2
 *    差速转弯时抵消, 直行时准确。
 * ============================================================
 */

#include "line_follower.h"
#include "../Motor/motor.h"
#include "../Motor/pid.h"
#include "ti_msp_dl_config.h"
#include <stdlib.h>  // for abs()

/* ============================================================
 *  巡线PID控制器实例
 * ============================================================ */
static pid_ctrl_t g_line_pid;

/* ============================================================
 *  当前巡航速度 (动态调整)
 * ============================================================ */
static int16_t g_base_speed = SPEED_CRUISE;

/* ============================================================
 *  里程计状态
 * ============================================================ */
static int32_t g_odom_left_start  = 0;
static int32_t g_odom_right_start = 0;
static float   g_odom_distance_mm = 0.0f;
static float   g_target_distance  = LAP_DISTANCE_MM;  // 目标距离

/* ============================================================
 *  巡线控制器初始化
 * ============================================================ */
void LineFollower_Init(void)
{
    /* 初始化巡线PID */
    PID_Init(&g_line_pid, LINE_KP, LINE_KI, LINE_KD,
             LINE_INT_LIMIT, LINE_OUTPUT_LIMIT);
    PID_SetTargetRange(&g_line_pid,
                       -LINE_OUTPUT_LIMIT, LINE_OUTPUT_LIMIT);

    /* 初始化里程计 */
    Odometer_Reset();

    /* 默认目标: 一圈 */
    g_target_distance = LAP_DISTANCE_MM;
    g_base_speed = SPEED_CRUISE;
}

/* ============================================================
 *  巡线控制主函数 (每20ms调用)
 *
 *  line_pos: ×100定点数, -350~+350
 *  raw: 传感器原始值
 *  distance_mm: 当前里程计距离
 * ============================================================ */
void LineFollower_Control(int16_t line_pos, uint8_t raw, float distance_mm)
{
    float differential = 0.0f;
    int16_t target_left  = 0;
    int16_t target_right = 0;

    /* ---- 1. 判断传感器状态 ---- */
    if (line_pos == 0x7FFF)  // 丢失
    {
        /* 保持当前速度继续前进, 等待恢复 */
        return;
    }

    /* ---- 2. 动态调整 base_speed ---- */
    int16_t abs_pos = abs(line_pos);

    if (distance_mm > (g_target_distance - 100.0f))
    {
        /* Phase 2: 最后10cm, 降速等A点信号 */
        g_base_speed = SPEED_APPROACH;
    }
    else if (abs_pos > CURVE_MEDIUM)
    {
        /* 急弯 */
        g_base_speed = SPEED_SLOW;
    }
    else
    {
        /* 直道或中弯 */
        g_base_speed = SPEED_CRUISE;
    }

    /* ---- 3. 巡线PID: 线位置误差(目标0) → 差分速度 ---- */
    differential = PID_Compute(&g_line_pid, 0.0f, (float)line_pos);

    /* ---- 4. 计算左右轮目标速度 (差分驱动) ---- */
    target_left  = g_base_speed + (int16_t)differential;
    target_right = g_base_speed - (int16_t)differential;

    /* ---- 5. 设置目标速度 (速度PID在100ms周期接手) ---- */
    /* 注意: g_target_speed_left/right 是 app_main.c 中的全局变量 */
    /* 通过Motor_SetSpeed的速度PID目标来间接控制 */
    /* 电机速度由外部的 PID_SpeedControl() 每100ms执行 */

    /* 这里设置外部全局变量的方式, 取决于app_main.c的具体实现 */
    /* 实际上现在我们直接调用Motor_SetSpeed为目标值会产生抖动 */
    /* 应该通过速度PID来平滑控制 */

    /* 为了与现有速度PID框架配合, 设置目标速度值的全局变量 */
    /* 这些变量在app_main.c中定义 */
    /* 与 app_main.h 中的 volatile 声明保持一致 */
    extern volatile int16_t g_target_speed_left;
    extern volatile int16_t g_target_speed_right;

    g_target_speed_left  = target_left;
    g_target_speed_right = target_right;
}

/* ============================================================
 *  获取当前base_speed
 * ============================================================ */
int16_t LineFollower_GetBaseSpeed(void)
{
    return g_base_speed;
}

/* ============================================================
 *  设置/获取目标距离
 * ============================================================ */
void LineFollower_SetTargetDistance(float dist_mm)
{
    g_target_distance = dist_mm;
}

float LineFollower_GetTargetDistance(void)
{
    return g_target_distance;
}

/* ============================================================
 *  里程计实现
 * ============================================================ */

/**
 * 重置里程计
 */
void Odometer_Reset(void)
{
    g_odom_left_start  = Encoder_GetAbsCountLeft();
    g_odom_right_start = Encoder_GetAbsCountRight();
    g_odom_distance_mm = 0.0f;
}

/**
 * 更新里程计 (每100ms在AppMain_run中调用)
 *
 * 取左右编码器平均:
 *   avg_delta = (Δleft + Δright) / 2
 *
 * 差速转弯时左+为正,右-为负,抵消后接近0 → 原地转弯不计里程
 * 直行时两者均为正 → 正确累计距离
 */
void Odometer_Update(void)
{
    int32_t left_abs  = Encoder_GetAbsCountLeft();
    int32_t right_abs = Encoder_GetAbsCountRight();

    int32_t left_delta  = left_abs  - g_odom_left_start;
    int32_t right_delta = right_abs - g_odom_right_start;

    /* 取左右平均数作为行驶距离 */
    int32_t avg_delta = (left_delta + right_delta) / 2;
    /* 取绝对值, 因为后退时增量可能为负 */
    if (avg_delta < 0) avg_delta = -avg_delta;

    g_odom_distance_mm = (float)avg_delta * DIST_PER_PULSE_MM;
}

/**
 * 获取当前行驶距离 (mm)
 */
float Odometer_GetDistanceMM(void)
{
    return g_odom_distance_mm;
}

/**
 * 获取行驶进度 (0.0 ~ 1.0+)
 */
float Odometer_GetProgress(void)
{
    if (g_target_distance <= 0.0f) return 0.0f;
    return g_odom_distance_mm / g_target_distance;
}
