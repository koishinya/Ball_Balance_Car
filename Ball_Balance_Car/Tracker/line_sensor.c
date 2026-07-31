/**
 * ============================================================
 *  line_sensor.c - YB-MUX04-2.0 8路红外巡线传感器驱动
 *
 *  通信: UART1 (PB4=TX, PB7=RX), 115200-8N1
 *  协议: MCU发送 $0,0,1# → 模块循环回复 $D,x1:v,...,x8:v#
 *  接线: 模块TX→PB7, 模块RX→PB4, 模块GND→GND, 模块5V→5V
 *  SysConfig实例: UART_LINE_SENSOR (原UART_K230)
 * ============================================================
 */

#include "line_sensor.h"
#include "ti_msp_dl_config.h"

/* ---- 局部状态 ---- */
static volatile uint8_t  g_raw_value      = 0;   // ISR写入, 主循环读取
static volatile bool     g_frame_received = false; // ISR置位, 主循环清除
static int16_t  g_line_position = 0;
static uint8_t  g_lost_count    = 0;
static bool     g_is_lost       = false;
static uint16_t g_no_data_ticks = 0;      // 无数据计数, 用于命令重发

/* ---- 帧解析状态机: 0=等$, 1=等D, 2=等,, 3=字段, 4=取值 ---- */
static uint8_t  g_parse_state   = 0;
static uint8_t  g_field_index   = 0;
static uint8_t  g_temp_value    = 0;

/* 前向声明: ISR中调用 */
static void parse_byte(uint8_t b);

/* ---- UART1 RX中断: 硬件FIFO半满时触发, 逐字节喂解析器 ---- */
void UART1_IRQHandler(void)
{
    int count = 0;
    while (!DL_UART_isRXFIFOEmpty(UART_LINE_SENSOR_INST) && count < 16) {
        parse_byte(DL_UART_receiveData(UART_LINE_SENSOR_INST));
        count++;
    }
}

/* ---- 解析一个字节 ---- */
static void parse_byte(uint8_t b)
{
    switch (g_parse_state) {
    case 0: g_parse_state = (b == '$') ? 1 : 0; break;
    case 1: g_parse_state = (b == 'D') ? 2 : 0; break;
    case 2:
        if (b == ',') { g_parse_state = 3; g_field_index = 0; g_temp_value = 0; }
        else g_parse_state = 0;
        break;
    case 3:
        if (b == ':') g_parse_state = 4;
        else if (b == '#') {
            g_raw_value      = g_temp_value;
            g_frame_received = true;
            g_parse_state    = 0;
        }
        break;
    case 4:
        if (b == '1' && g_field_index < 8) g_temp_value |= (1 << g_field_index);
        g_field_index++;
        g_parse_state = 3;
        break;
    }
}

/* ---- 发送启动命令 ---- */
static void send_start_cmd(void)
{
    const char *cmd = YB_MUX04_CMD_DIGITAL;
    while (*cmd) {
        while (DL_UART_isTXFIFOFull(UART_LINE_SENSOR_INST)) { }
        DL_UART_transmitData(UART_LINE_SENSOR_INST, (uint8_t)(*cmd));
        cmd++;
    }
}

void LineSensor_Init(void)
{
    g_parse_state  = 0;
    g_field_index  = 0;
    g_temp_value   = 0;
    g_raw_value    = 0;
    g_no_data_ticks = 0;

    send_start_cmd();

    g_line_position = 0;
    g_lost_count    = 0;
    g_is_lost       = false;
}

uint8_t LineSensor_Read(void)
{
    /* g_raw_value由ISR异步更新, 此处检查是否在最近20ms内收到过完整帧 */
    if (g_frame_received) {
        g_frame_received = false;
        g_no_data_ticks  = 0;
    } else {
        g_no_data_ticks++;
        /* 超1秒(50次×20ms)未收到完整帧则重发启动命令 */
        if (g_no_data_ticks >= 50) {
            g_no_data_ticks = 0;
            send_start_cmd();
        }
    }

    uint8_t data = g_raw_value;

    if (data == 0x00) {
        g_lost_count++;
        if (g_lost_count >= LOST_THRESHOLD) g_is_lost = true;
    } else {
        g_lost_count = 0;
        g_is_lost    = false;
    }

    return data;
}

uint8_t LineSensor_CountConsecutiveBlack(uint8_t raw)
{
    uint8_t max_cnt = 0, cur_cnt = 0;
    for (int i = 0; i < 8; i++) {
        if (raw & (1 << i)) { cur_cnt++; if (cur_cnt > max_cnt) max_cnt = cur_cnt; }
        else cur_cnt = 0;
    }
    return max_cnt;
}

bool LineSensor_IsALine(uint8_t raw)
    { return (LineSensor_CountConsecutiveBlack(raw) >= A_LINE_MIN_BLACK); }

bool     LineSensor_IsLost(void)    { return g_is_lost; }
uint8_t  LineSensor_GetRaw(void)    { return g_raw_value; }

int16_t LineSensor_GetPosition(void)
{
    static const int16_t w[8] = { -350, -250, -150, -50, 50, 150, 250, 350 };
    uint8_t raw = g_raw_value;
    int32_t sum_w = 0, sum_a = 0;

    if (raw == 0x00 || g_is_lost) { g_line_position = 0x7FFF; return 0x7FFF; }
    if (raw == 0xFF)              { g_line_position = 0;      return 0;      }

    for (int i = 0; i < 8; i++)
        if (raw & (1 << i)) { sum_w += w[i]; sum_a++; }

    g_line_position = (sum_a > 0) ? (int16_t)(sum_w / sum_a) : 0x7FFF;
    return g_line_position;
}
