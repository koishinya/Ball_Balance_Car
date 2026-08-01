/**
 * ============================================================
 *  app_cmd.h - 串口命令模块
 *
 *  命令集:
 *    A <deg>       闭环转到目标角度并保持
 *    Z             当前位置设为0° (摆杆水平校准)
 *    M <n> <rate>  开环转 n 步
 *    P <ms>        编码器打印间隔 (调试瞬态用)
 *    X             停止
 *    D             释放电机 (解除锁轴)
 *    E             编码器读数 (一次)
 *    S             状态查询 (闭环+步进)
 *    H             帮助
 *
 *  校准方式: 串口 Z (S2按键已放弃, 被小车循迹启动占用)
 * ============================================================
 */

#ifndef __APP_CMD_H__
#define __APP_CMD_H__

#include <stdint.h>

/**
 * @brief 命令模块初始化
 */
void CMD_Init(void);

/**
 * @brief 主循环调用: 轮询串口命令并解析
 */
void CMD_Poll(void);

/**
 * @brief 设置编码器打印间隔 (由main提供实现, P <ms>命令调用)
 * @param ms 打印间隔毫秒 (最小20)
 */
void Sys_SetPrintInterval(uint16_t ms);

/**
 * @brief 获取系统毫秒节拍 (由main的TIMG7 1ms中断维护)
 * @return 自启动以来的毫秒数
 */
uint32_t Sys_GetTickMs(void);

#endif /* __APP_CMD_H__ */
