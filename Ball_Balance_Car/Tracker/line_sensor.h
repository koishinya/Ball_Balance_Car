/**
 * ============================================================
 *  line_sensor.h - YB-MUX04-2.0 8路红外巡线传感器驱动
 *
 *  硬件: MSPM0G3507 + YB-MUX04-2.0 (亚博智能)
 *
 *  通信协议: UART 串口 (115200-8N1)
 *    - MCU 发送: $0,0,1#  开启数字数据输出
 *    - 模块回复: $D,x1:0,x2:1,x3:0,...#  循环发送
 *
 *  接线: 模块 TX → PB7(UART1_RX), 模块 RX → PB4(UART1_TX)
 * ============================================================
 */

#ifndef __LINE_SENSOR_H__
#define __LINE_SENSOR_H__

#include <stdint.h>
#include <stdbool.h>

/* ============================================================
 *  YB-MUX04-2.0 UART 协议参数
 * ============================================================ */
#define YB_MUX04_CMD_DIGITAL    "$0,0,1#"  // 仅输出数字数据
#define YB_MUX04_BAUD           115200

/* ============================================================
 *  A点启停线检测参数
 * ============================================================ */
#define A_LINE_MIN_BLACK        4       // 至少连续4个探头检测到黑线 = A点
#define A_LINE_CONFIRM_CNT      3       // 连续确认次数 (防抖动)

/* ============================================================
 *  丢失检测参数
 * ============================================================ */
#define LOST_THRESHOLD          5       // 连续5次全0判为丢失

/* ============================================================
 *  函数声明
 * ============================================================ */

void LineSensor_Init(void);

/** @return uint8_t bit7=X8 ... bit0=X1, 1=黑线, 0xFF=无新数据 */
uint8_t LineSensor_Read(void);

/** @return int16_t 范围 -350~+350, 0=居中, 0x7FFF=丢失 */
int16_t LineSensor_GetPosition(void);

/** @return 最近一次原始传感器值 */
uint8_t LineSensor_GetRaw(void);

/** @return true = 检测到A点启停线 */
bool LineSensor_IsALine(uint8_t raw);

/** @return true = 丢失黑线 */
bool LineSensor_IsLost(void);

/** @return 传感器原始值中连续为1的最大位数 */
uint8_t LineSensor_CountConsecutiveBlack(uint8_t raw);

#endif /* __LINE_SENSOR_H__ */
