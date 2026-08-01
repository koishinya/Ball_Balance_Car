/**
 * ============================================================
 *  cal_flash.h - 水平校准值 flash 存储
 *
 *  用途: 把"摆杆水平对应的编码器PWM绝对角"存进flash,
 *        断电重启后自动恢复 0° = 水平 (方案B, 永久校准)
 *
 *  存储: main flash 最后 1KB 扇区 (0x1FC00), 程序远小于此不冲突
 *  布局: [MAGIC 0xCA1A5A1A] [level_pwm_x100]  (各占1个32位字, 8字节对齐)
 * ============================================================
 */

#ifndef __CAL_FLASH_H__
#define __CAL_FLASH_H__

#include <stdint.h>
#include <stdbool.h>

/* ============================================================
 *  存储参数
 * ============================================================ */
#define CAL_FLASH_ADDR     0x0001FC00   /* main flash 最后1KB扇区 */
#define CAL_MAGIC          0xCA1A5A1A   /* 有效标记 */

/* ============================================================
 *  函数
 * ============================================================ */

/**
 * @brief 从flash读水平校准值
 * @param level_pwm_x100 输出: 水平对应的PWM绝对角×100 (0~36000)
 * @return true=读到有效校准
 */
bool Cal_Load(uint32_t *level_pwm_x100);

/**
 * @brief 写水平校准值到flash (擦除+写入, 需~20ms)
 * @param level_pwm_x100 水平对应的PWM绝对角×100
 * @return true=成功
 */
bool Cal_Store(uint32_t level_pwm_x100);

#endif /* __CAL_FLASH_H__ */
