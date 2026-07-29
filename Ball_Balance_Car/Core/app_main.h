/**
 * ============================================================
 *  app_main.h - 正式应用主模块
 *  功能: 送药小车任务调度, 状态机, PID速度闭环
 *  
 *  配合K230视觉模块实现寻线和定点停车
 * ============================================================
 */

#ifndef APP_MAIN_H
#define APP_MAIN_H

#include <stdint.h>
#include <stdbool.h>

/* ============================================================
 *  系统节拍
 * ============================================================ */
#define SYSTICK_100MS           (10)    // 100ms = 10次10ms中断
#define MS_PER_TICK             (10)    // 每个硬件定时器中断=10ms

/* ============================================================
 *  送药任务状态机
 * ============================================================ */
typedef enum {
    TASK_IDLE        = 0,    // 空闲等待
    TASK_GOING       = 1,    // 前往目标病房
    TASK_ARRIVED     = 2,    // 到达目标, 等待卸药
    TASK_RETURNING   = 3,    // 返回药房
    TASK_BACK_HOME   = 4,    // 已回到药房
    TASK_EMERGENCY   = 5     // 紧急停止
} task_state_t;

/* ============================================================
 *  运动控制枚举
 * ============================================================ */
typedef enum {
    MOVE_STOP        = 0,
    MOVE_FORWARD     = 1,
    MOVE_BACKWARD    = 2,
    MOVE_TURN_LEFT   = 3,
    MOVE_TURN_RIGHT  = 4
} move_cmd_t;

/* ============================================================
 *  外部全局变量 (供中断和状态机访问)
 * ============================================================ */
extern volatile uint8_t  g_sys_tick_100ms;
extern volatile uint32_t g_sys_tick_ms;
extern volatile task_state_t g_task_state;

/* ============================================================
 *  函数声明
 * ============================================================ */

/** @brief 应用初始化 (SysConfig + 各模块) */
void AppMain_init(void);

/** @brief 应用主循环调度 */
void AppMain_run(void);

/** @brief K230指令处理 */
void Process_Command(uint8_t cmd);

/** @brief 状态机更新 (每100ms调用) */
void Task_StateMachine_Update(void);

/** @brief PID初始化 (左右控制器) */
void PID_InitAll(void);

/** @brief PID速度控制 (每100ms调用) */
void PID_SpeedControl(void);

/** @brief LED状态指示 */
void LED_SetBusy(bool busy);
void LED_SetArrived(void);
void LED_SetHome(void);
void LED_SetBlue(void);
void LED_SetError(void);

#endif /* APP_MAIN_H */
