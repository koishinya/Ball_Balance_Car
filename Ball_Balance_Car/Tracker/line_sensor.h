/**
 * ============================================================
 *  line_sensor.h - YB-MUX04-2.0 8路红外巡线传感器驱动
 *
 *  硬件: MSPM0G3507 + YB-MUX04-2.0 (亚博智能)
 *
 *  通信协议: I2C
 *    - 设备地址: 0x12 (7-bit)
 *    - 数据寄存器: 0x30 (只读, bit=1=黑线)
 *    - 校准寄存器: 0x01 (只写)
 *
 *  传感器布局 (从车头方向看, X1~X8从左到右):
 *    X1  X2  X3  X4  X5  X6  X7  X8
 *    ←—— 8cm 总宽, 约1.14cm间距 ——→
 *
 *  接线: SDA→PA16, SCL→PA29 (I2C1)
 *  注意: MSPM0G3507 LQFP-64 上 PA12/PA13 无 I2C 功能, 以实际 SysConfig 配置为准
 * ============================================================
 */

#ifndef __LINE_SENSOR_H__
#define __LINE_SENSOR_H__

#include <stdint.h>
#include <stdbool.h>

/* ============================================================
 *  YB-MUX04-2.0 I2C 协议参数
 * ============================================================ */
#define YB_MUX04_I2C_ADDR       0x12    // 7-bit I2C设备地址
#define YB_MUX04_REG_DATA       0x30    // 数字状态寄存器 (只读)
#define YB_MUX04_REG_CALIB      0x01    // 校准控制寄存器 (只写: 1=进入校准, 0=退出)

/* ============================================================
 *  A点启停线检测参数
 *
 *  传感器跨距8cm, A点5cm启停线约覆盖4~5个探头。
 *  检测到≥4个连续探头同时变黑 → 判为A点启停线。
 * ============================================================ */
#define A_LINE_MIN_BLACK        4       // 至少连续4个探头检测到黑线 = A点
#define A_LINE_CONFIRM_CNT      3       // 连续确认次数 (防抖动)

/* ============================================================
 *  丢失检测参数
 * ============================================================ */
#define LOST_THRESHOLD          5       // 连续5次全0判为丢失
#define FILTER_ORDER            3       // 中值滤波阶数

/* ============================================================
 *  函数声明
 * ============================================================ */

/**
 * @brief 初始化巡线传感器 (I2C由SysConfig初始化, 此函数做后处理)
 */
void LineSensor_Init(void);

/**
 * @brief 读取8路传感器状态 (I2C轮询)
 * @return uint8_t  bit7=X8 ... bit0=X1, 1=黑线
 */
uint8_t LineSensor_Read(void);

/**
 * @brief 计算线位置 (加权平均, 定点数放大100倍)
 * @return int16_t 范围 -350 ~ +350, 0=居中
 *         -350=线在最左侧X1, +350=线在最右侧X8
 *         特殊值: 0x7FFF = 丢失
 */
int16_t LineSensor_GetPosition(void);

/**
 * @brief 获取最近一次原始传感器值
 * @return uint8_t
 */
uint8_t LineSensor_GetRaw(void);

/**
 * @brief 检测A点启停线 (连续多个探头检测到黑线)
 * @param raw  原始传感器值
 * @return true = 检测到A点启停线
 */
bool LineSensor_IsALine(uint8_t raw);

/**
 * @brief 检查是否丢失黑线 (连续多次全0)
 * @return true = 丢失
 */
bool LineSensor_IsLost(void);

/**
 * @brief 统计传感器原始值中连续为1的最大位数
 * @param raw  传感器原始值
 * @return 最大连续位数 (0~8)
 */
uint8_t LineSensor_CountConsecutiveBlack(uint8_t raw);

#endif /* __LINE_SENSOR_H__ */
