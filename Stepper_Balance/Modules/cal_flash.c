/**
 * ============================================================
 *  cal_flash.c - 水平校准值 flash 存储实现
 *
 *  写流程 (参照SDK flashctl_multiple_size_write):
 *    unprotect扇区 → eraseMemoryFromRAM(扇区) → program两个32位字
 *  读流程: 直接读flash地址, 校验MAGIC
 * ============================================================
 */

#include "cal_flash.h"
#include "ti_msp_dl_config.h"

/* ============================================================
 *  读校准 (校验MAGIC)
 * ============================================================ */
bool Cal_Load(uint32_t *level_pwm_x100)
{
    volatile uint32_t *p = (volatile uint32_t *)CAL_FLASH_ADDR;

    if (p[0] != CAL_MAGIC) return false;   /* 未校准过或数据无效 */
    *level_pwm_x100 = p[1];
    return true;
}

/* ============================================================
 *  写校准 (擦除扇区 + 写2字)
 * ============================================================ */
bool Cal_Store(uint32_t level_pwm_x100)
{
    uint32_t magic = CAL_MAGIC;

    /* 1. 解锁扇区 (main区域) */
    DL_FlashCTL_unprotectSector(FLASHCTL, CAL_FLASH_ADDR,
                                DL_FLASHCTL_REGION_SELECT_MAIN);

    /* 2. 擦除整个1KB扇区 */
    if (DL_FlashCTL_eraseMemoryFromRAM(FLASHCTL, CAL_FLASH_ADDR,
                                       DL_FLASHCTL_COMMAND_SIZE_SECTOR)
        == DL_FLASHCTL_COMMAND_STATUS_FAILED)
    {
        return false;
    }

    /* 3. 写 magic (32位, 8字节对齐地址) */
    DL_FlashCTL_unprotectSector(FLASHCTL, CAL_FLASH_ADDR,
                                DL_FLASHCTL_REGION_SELECT_MAIN);
    if (DL_FlashCTL_programMemoryFromRAM32WithECCGenerated(
            FLASHCTL, CAL_FLASH_ADDR, &magic)
        == DL_FLASHCTL_COMMAND_STATUS_FAILED)
    {
        return false;
    }

    /* 4. 写 level_pwm_x100 (下一个8字节对齐地址) */
    DL_FlashCTL_unprotectSector(FLASHCTL, CAL_FLASH_ADDR,
                                DL_FLASHCTL_REGION_SELECT_MAIN);
    if (DL_FlashCTL_programMemoryFromRAM32WithECCGenerated(
            FLASHCTL, (CAL_FLASH_ADDR + 8), &level_pwm_x100)
        == DL_FLASHCTL_COMMAND_STATUS_FAILED)
    {
        return false;
    }

    return true;
}
