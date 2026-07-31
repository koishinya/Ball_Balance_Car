/**
 * ============================================================
 *  app_main.h - 正式应用主模块
 *  功能: H题 车载平衡滚球运动控制系统 - 黑线循迹任务
 *
 *  编译开关 (build_config.h):
 *    BOARD_IO_TEST_MODE = 1 → 板级测试 (Tests/)
 *    BOARD_IO_TEST_MODE = 0 → 正式循迹应用
 * ============================================================
 */

#ifndef APP_MAIN_H
#define APP_MAIN_H

#include <stdint.h>
#include <stdbool.h>

/* ============================================================
 *  系统节拍 (TIMG0=20ms)
 *
 *  g_sys_tick_ms 每次中断 += MS_PER_TICK (=20)
 *  g_sys_tick_20ms  = 每20ms置位 (巡线控制)
 *  g_sys_tick_100ms = 每100ms置位 (速度PID)
 * ============================================================ */
#define SYSTICK_20MS            (1)     // 20ms = 1次中断
#define SYSTICK_100MS           (5)     // 100ms = 5次中断
#define MS_PER_TICK             (20)    // 每个硬件中断=20ms

/* ============================================================
 *  巡线任务状态机
 * ============================================================ */
typedef enum {
    LF_IDLE        = 10,    // 空闲, 等待S2按键
    LF_START       = 11,    // 启动, 重置里程计
    LF_RUNNING     = 12,    // 巡线中 (20ms控制循环)
    LF_STOPPING    = 13,    // 检测到A点, 刹车
    LF_COMPLETE    = 14     // 完成, 显示结果
} lf_state_t;

/* ============================================================
 *  外部全局变量 (供中断和状态机共享)
 * ============================================================ */
extern volatile uint8_t  g_sys_tick_20ms;    // 20ms标志位
extern volatile uint8_t  g_sys_tick_100ms;   // 100ms标志位
extern volatile uint32_t g_sys_tick_ms;      // 毫秒计数 (每次中断+20)
extern volatile lf_state_t   g_lf_state;      // 循迹模式状态

/* ---- 巡线模式全局变量 ---- */
extern volatile uint32_t g_lap_start_ms;      // 起步时刻 (ms)
extern volatile uint8_t  g_a_line_count;      // A点确认计数
extern volatile uint8_t  g_lap_count;         // 圈数计数
extern volatile uint8_t  g_a_point_armed;     // A点检测武装 (1=允许, 0=必须先离开再检测)

/* ---- PID速度目标 ---- */
extern volatile int16_t g_target_speed_left;
extern volatile int16_t g_target_speed_right;

/* ============================================================
 *  函数声明
 * ============================================================ */
void AppMain_init(void);
void AppMain_run(void);
void PID_InitAll(void);
void PID_SpeedControl(void);
void LineFollow_Init(void);
void LineFollow_StateMachine(void);
void LED_SetBlue(void);
void LED_SetArrived(void);
void LED_SetHome(void);

/* ============================================================
 *  按键处理 (S2 = PB21, PULL_UP, 按下=低电平)
 * ============================================================ */
bool Button_IsS2Pressed(void);

#endif /* APP_MAIN_H__ */
