# ST7735 非阻塞显示接口说明

显示模块位于 `Ball_Balance_Car/Screen/st7735.h`。屏幕分辨率为
128×160，坐标原点位于左上角，`x` 向右增加，`y` 向下增加。

## 工作方式

`St7735_init()` 在启动阶段完成 SysConfig、GPIO、SPI、屏幕控制器和
DMA 中断初始化。该函数包含屏幕上电所需的延时，因此是阻塞式的，只应在
程序启动时调用一次。初始化时会先等待 LCD 供电和复位信号稳定，再产生
完整的硬件复位脉冲；不要在应用层省略或重复实现这段时序。

其他绘制函数只把任务提交到 4 项 FIFO 队列，不等待像素发送完成。每次
主循环必须调用一次 `St7735_process()`，由它生成最多 4 行的 RGB565
数据并启动 SPI TX DMA。

```c
#include "Screen/st7735.h"

void AppMain_init(void)
{
    St7735_init();
    (void)St7735_fillScreen(ST7735_COLOR_WHITE);
}

void AppMain_run(void)
{
    St7735_process();

    /* 其他小车控制、传感器和通信逻辑 */
}
```

## 返回值和忙状态

所有绘制接口都返回 `bool`：

- `true`：参数有效，并已成功加入任务队列。
- `false`：参数无效、文字过长、RLE 数据无效或任务队列已满。

`St7735_isBusy()` 在有活动任务或排队任务时返回 `true`。返回 `false`
表示之前提交的内容已经通过 SPI 完整发送。

## 颜色

颜色使用 RGB565 格式。模块预定义了以下常用颜色：

```c
ST7735_COLOR_BLACK
ST7735_COLOR_WHITE
ST7735_COLOR_RED
ST7735_COLOR_GREEN
ST7735_COLOR_BLUE
```

## 绘制接口

```c
bool St7735_fillScreen(uint16_t color);
bool St7735_fillRect(uint16_t x, uint16_t y,
                     uint16_t width, uint16_t height,
                     uint16_t color);
bool St7735_drawPixel(uint16_t x, uint16_t y, uint16_t color);
```

`fillRect()` 会裁剪超出屏幕右侧或底部的区域。宽度或高度为零、起点位于
屏幕外时提交失败。

```c
bool St7735_drawChar(uint16_t x, uint16_t y, char character,
                     uint16_t foreground, uint16_t background,
                     uint8_t scale);

bool St7735_drawString(uint16_t x, uint16_t y, const char *text,
                       uint16_t foreground, uint16_t background,
                       uint8_t scale);
```

字体支持空格到 `~` 的可打印 ASCII。基础字形为 5×7 像素，`scale`
必须为大于零的整数。文字采用不透明绘制：字形像素使用 `foreground`，
其余像素使用 `background`。字符串会在提交时复制，最大长度为 20 个
字符，因此调用方随后可以安全复用原字符串缓冲区。

```c
(void)St7735_drawString(
    4U, 8U, "hello world",
    ST7735_COLOR_BLUE, ST7735_COLOR_WHITE, 2U);
```

`4U`、`8U` 中的 `U` 表示无符号整数字面量，适合与 `uint16_t`、
`uint8_t` 参数一起使用。

```c
bool St7735_drawRleImage(uint16_t x, uint16_t y,
                         uint16_t width, uint16_t height,
                         const uint16_t *palette,
                         const uint8_t *rleData,
                         uint32_t rleLength);
```

RLE 图像的调色板和压缩数据不会被复制，在显示任务完成前必须保持有效。
把数据定义为 `static const` 可使其一直保存在 Flash 中，当前
`pic_test` 就采用这种方式。

## 动态参数与脏标志

速度等数值更新速度可能高于屏幕刷新速度。应用层应只保存最新值，不为每次
变化排队。下面的写法保证传输期间发生多次更新时，完成后只显示最新速度：

```c
#include <stdbool.h>
#include <stdio.h>
#include "Screen/st7735.h"

static uint16_t gLatestSpeed;
static bool gSpeedDirty = true;

void Display_setSpeed(uint16_t speed)
{
    if (speed != gLatestSpeed) {
        gLatestSpeed = speed;
        gSpeedDirty = true;
    }
}

void Display_run(void)
{
    char text[16];

    St7735_process();

    if (gSpeedDirty && !St7735_isBusy()) {
        (void)snprintf(text, sizeof(text), "speed:%03u", gLatestSpeed);
        if (St7735_drawString(
                4U, 4U, text,
                ST7735_COLOR_BLUE, ST7735_COLOR_WHITE, 2U)) {
            gSpeedDirty = false;
        }
    }
}
```

使用固定宽度格式（例如 `%03u`）可以让新旧文字区域相同，不会遗留旧字符。
如果文本宽度会变化，应先提交背景矩形，再提交不透明文字；任一提交失败时
保留 dirty 标志，等队列有空间后重试。

`cur_func` 可以使用相同方法放在第二行，例如：

```c
(void)St7735_drawString(
    4U, 22U, "cur_func:02",
    ST7735_COLOR_BLUE, ST7735_COLOR_WHITE, 2U);
```

项目还提供 `BOARD_IO_TEST_MODE=4` 的 DMA 压力测试。它快速更新
`speed` 和 `cur_func` 的最新值，同时只在上一帧完成后提交新帧。
`gScreenDmaTestBusyIterations` 持续增加可证明 DMA 传输期间主循环仍在运行；
`gScreenDmaTestValueUpdates` 大于 `gScreenDmaTestSubmittedFrames` 可证明旧数值
没有逐个排队，而是采用 latest-wins。

## 实体复位与白屏保护

实体复位键与 CCS 的 System Reset 不完全相同。按键释放时可能存在抖动，
而 MCU 和 LCD 控制器的供电、复位信号释放时间也可能不同。此前出现的现象是：
大多数复位可以正常显示，但少数情况下白底已经写入，后续图片传输没有继续，
最终屏幕保持白色。

当前实现包含以下保护：

- `St7735_init()` 在拉低 LCD `RES` 前先保持高电平并等待 50 ms，然后保持
  低电平 50 ms，释放后再等待 150 ms。
- 启动显示任务前主动禁用 DMA 通道、清除 DMA 状态和 NVIC pending 状态，
  避免复位前的残留状态影响新一轮传输。
- DMA 完成通常由 `DMA_IRQHandler()` 通知主循环；如果完成状态已经产生但
  ISR 没有及时执行，`St7735_process()` 会轮询 DMA 原始中断状态并继续状态机。
- ISR 与轮询路径在完成瞬间采用互斥检查，防止同一个 DMA 块被重复确认。
- `pic_test` 先提交白底，确认白底任务完成后才提交图片；如果队列提交失败，
  主循环会保留当前阶段并重试，不会静默丢失图片任务。

以下全局计数可在 CCS Expressions 中用于诊断：

```c
gSt7735DmaIrqCompletions
gSt7735DmaPolledCompletions
gPicTestSubmitFailures
```

- `gSt7735DmaIrqCompletions`：由 DMA ISR 正常确认的行块数量。
- `gSt7735DmaPolledCompletions`：ISR 未接管时，由主循环轮询确认的行块数量；
  非零不代表传输失败，表示兜底路径发挥了作用。
- `gPicTestSubmitFailures`：图片测试任务的提交失败次数；正常应为 0。

当前 `pic_test` 的 160 行白底需要 40 个 4 行块，114 行图片需要 29 个行块，
完整显示共计 69 个 DMA 块。实测正常启动时完成计数总和为：

```text
gSt7735DmaIrqCompletions + gSt7735DmaPolledCompletions = 69
gPicTestSubmitFailures = 0
```

如果再次出现白屏，先不要继续按复位键，应立即连接 CCS 并读取上述计数。
若完成计数小于 69，说明传输状态机或 SPI DMA 触发没有继续；若完成计数为
69 但仍为白屏，应优先检查 LCD `RES`、`CS`、供电和接地连接，以及实体复位
过程中 LCD 模组是否同时掉电。

## 使用限制

- 不要在中断服务函数中提交或处理显示任务。
- DMA 传输期间不要修改 RLE 调色板或压缩数据。
- 不要直接修改 1,024 B DMA 行缓冲；它由屏幕模块独占。
- `St7735_process()` 不会等待 DMA，但地址窗口命令仍包含很短的阻塞
  SPI 写操作。
- `St7735_drawString()` 不自动换行；文字超出屏幕边界时提交失败。
