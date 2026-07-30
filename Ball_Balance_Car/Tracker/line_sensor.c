/**
 * ============================================================
 *  line_sensor.c - YB-MUX04-2.0 8路红外巡线传感器驱动
 *
 *  通过I2C1读取YB-MUX04模块的寄存器0x30获得8路数字检测值。
 *  I2C控制器由SysConfig初始化(I2C_LINE_SENSOR_INST, PA16=SDA, PA29=SCL)。
 *
 *  I2C读取时序:
 *    START + addr(W) + reg(0x30) + REPEATED_START + addr(R) + data + NACK + STOP
 * ============================================================
 */

#include "line_sensor.h"
#include "ti_msp_dl_config.h"

/* ============================================================
 *  局部状态
 * ============================================================ */
static uint8_t  g_raw_value      = 0;      // 最近一次原始值
static int16_t  g_line_position  = 0;      // 最近一次线位置
static uint8_t  g_lost_count     = 0;      // 连续丢失计数
static bool     g_is_lost        = false;  // 丢失标志

/* ============================================================
 *  巡线传感器初始化
 *
 *  I2C控制器已在SYSCFG_DL_init()中初始化，
 *  此处执行模块相关后处理。
 * ============================================================ */
void LineSensor_Init(void)
{
    /* I2C_LINE_SENSOR_INST 由 SysConfig 生成并初始化 */

    /* 清除FIFO和状态 */
    DL_I2C_resetControllerTransfer(I2C_LINE_SENSOR_INST);

    /* 清零本地状态 */
    g_raw_value     = 0;
    g_line_position = 0;
    g_lost_count    = 0;
    g_is_lost       = false;
}

/* ============================================================
 *  读取8路传感器原始状态
 *
 *  I2C轮询方式读取YB-MUX04寄存器0x30。
 *  包含超时保护，防止I2C总线挂死。
 *
 *  return: bit7=X8 ... bit0=X1, 1=检测到黑线
 *          超时返回0xFF (调用方可检测并重试)
 * ============================================================ */
uint8_t LineSensor_Read(void)
{
    uint8_t data = 0;
    uint32_t timeout;
    uint8_t reg_addr = YB_MUX04_REG_DATA;

    /* ---- Phase 1: 发送寄存器地址 (写阶段) ---- */
    DL_I2C_resetControllerTransfer(I2C_LINE_SENSOR_INST);

    /* 填充TX FIFO: 寄存器地址 0x30 */
    DL_I2C_fillControllerTXFIFO(I2C_LINE_SENSOR_INST, &reg_addr, 1);

    /* 等待I2C总线空闲 */
    timeout = 50000;
    while (!(DL_I2C_getControllerStatus(I2C_LINE_SENSOR_INST) &
             DL_I2C_CONTROLLER_STATUS_IDLE) && --timeout);
    if (timeout == 0) return 0xFF;

    /* 启动写传输 (Start + 地址 + 数据 + Stop) */
    DL_I2C_startControllerTransfer(I2C_LINE_SENSOR_INST, YB_MUX04_I2C_ADDR,
                                   DL_I2C_CONTROLLER_DIRECTION_TX, 1);

    /* 等待传输完成, 超时防止死锁 */
    timeout = 50000;
    while ((DL_I2C_getControllerStatus(I2C_LINE_SENSOR_INST) &
            DL_I2C_CONTROLLER_STATUS_BUSY) && --timeout);

    if (timeout == 0)
    {
        /* I2C超时, 复位 */
        DL_I2C_resetControllerTransfer(I2C_LINE_SENSOR_INST);
        return 0xFF;
    }

    /* 检查发送错误 (NACK等) */
    if (DL_I2C_getControllerStatus(I2C_LINE_SENSOR_INST) &
        DL_I2C_CONTROLLER_STATUS_ERROR)
    {
        DL_I2C_resetControllerTransfer(I2C_LINE_SENSOR_INST);
        return 0xFF;
    }

    /* ---- Phase 2: 接收数据 (读阶段) ---- */

    /* 等待I2C总线空闲后再启动读传输 */
    timeout = 50000;
    while (!(DL_I2C_getControllerStatus(I2C_LINE_SENSOR_INST) &
             DL_I2C_CONTROLLER_STATUS_IDLE) && --timeout);
    if (timeout == 0) return 0xFF;

    /* 启动读传输 (Start + 地址 + 数据 + Stop) */
    DL_I2C_startControllerTransfer(I2C_LINE_SENSOR_INST, YB_MUX04_I2C_ADDR,
                                   DL_I2C_CONTROLLER_DIRECTION_RX, 1);

    /* 等待RX FIFO非空 */
    timeout = 50000;
    while (DL_I2C_isControllerRXFIFOEmpty(I2C_LINE_SENSOR_INST) && --timeout);

    if (timeout > 0)
    {
        /* 读取数据 */
        data = DL_I2C_receiveControllerData(I2C_LINE_SENSOR_INST);
    }
    else
    {
        /* I2C超时 */
        DL_I2C_resetControllerTransfer(I2C_LINE_SENSOR_INST);
        return 0xFF;
    }

    /* 保存原始值 */
    g_raw_value = data;

    /* 更新丢失状态 */
    if (data == 0x00)
    {
        g_lost_count++;
        if (g_lost_count >= LOST_THRESHOLD)
        {
            g_is_lost = true;
        }
    }
    else
    {
        g_lost_count = 0;
        g_is_lost    = false;
    }

    return data;
}

/* ============================================================
 *  统计原始值中连续为1的位数
 *
 *  用于检测A点5cm启停线。
 *  正常循迹线宽1.8cm, 约覆盖1~2个探头。
 *  A点线宽5cm, 约覆盖4~5个探头。
 *
 *  eg. raw = 0b00111100 → return 4
 *      raw = 0b00011000 → return 2 (普通循迹线)
 *      raw = 0b11111111 → return 8 (全部黑)
 * ============================================================ */
uint8_t LineSensor_CountConsecutiveBlack(uint8_t raw)
{
    uint8_t max_cnt = 0;
    uint8_t cur_cnt = 0;

    for (int i = 0; i < 8; i++)
    {
        if (raw & (1 << i))
        {
            cur_cnt++;
            if (cur_cnt > max_cnt)
            {
                max_cnt = cur_cnt;
            }
        }
        else
        {
            cur_cnt = 0;
        }
    }
    return max_cnt;
}

/* ============================================================
 *  检测A点启停线
 *
 *  当连续多个探头同时检测到黑线时(≥4), 判为A点5cm线。
 *  需要调用方连续确认 A_LINE_CONFIRM_CNT 次防抖动。
 *
 *  raw: 传感器原始值
 *  return: true = 疑似A点启停线
 * ============================================================ */
bool LineSensor_IsALine(uint8_t raw)
{
    uint8_t cnt = LineSensor_CountConsecutiveBlack(raw);
    return (cnt >= A_LINE_MIN_BLACK);
}

/* ============================================================
 *  检查是否丢失黑线
 * ============================================================ */
bool LineSensor_IsLost(void)
{
    return g_is_lost;
}

/* ============================================================
 *  获取最近一次原始值
 * ============================================================ */
uint8_t LineSensor_GetRaw(void)
{
    return g_raw_value;
}

/* ============================================================
 *  计算线位置 (加权平均法)
 *
 *  将传感器按物理位置赋予权重:
 *    X1=-3.5  X2=-2.5  X3=-1.5  X4=-0.5
 *    X5=+0.5  X6=+1.5  X7=+2.5  X8=+3.5
 *
 *  line_pos = Σ(detect_i × weight_i) / Σ(detect_i)
 *
 *  返回值放大100倍作为定点数:
 *    -350 ~ +350, 0=居中
 *    0x7FFF = 丢失 (调用方需检查)
 *
 *  注意: 先判断是否全0或全1, 特殊情况特殊处理。
 * ============================================================ */
int16_t LineSensor_GetPosition(void)
{
    /*  修正: 更精确的权重分配 */
    static const int16_t weights_fixed[8] = {
        -350, -250, -150, -50, 50, 150, 250, 350
    };

    uint8_t raw = g_raw_value;
    int32_t sum_weighted = 0;
    int32_t sum_active = 0;

    /* 特殊情况: 全0 = 丢失 */
    if (raw == 0x00 || g_is_lost)
    {
        g_line_position = 0x7FFF;  // 特殊标志
        return 0x7FFF;
    }

    /* 特殊情况: 全1 = 可能压在粗线上, 返回居中 */
    if (raw == 0xFF)
    {
        g_line_position = 0;
        return 0;
    }

    /* 加权平均 */
    for (int i = 0; i < 8; i++)
    {
        if (raw & (1 << i))
        {
            sum_weighted += weights_fixed[i];
            sum_active++;
        }
    }

    if (sum_active > 0)
    {
        g_line_position = (int16_t)(sum_weighted / sum_active);
    }
    else
    {
        g_line_position = 0x7FFF;
    }

    return g_line_position;
}
