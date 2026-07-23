# ST7735 屏幕接口操作说明

显示模块文件位于 `DrugDeliveryCar/Screen/st7735.h`。屏幕分辨率为 128×160，坐标原点在左上角：`x` 向右增加，`y` 向下增加。

## 初始化

程序启动时仅调用一次初始化。它会完成已配置 SPI、GPIO 和屏幕控制器的初始化。

```c
#include "Screen/st7735.h"

void AppMain_init(void)
{
    St7735_init();
    St7735_fillScreen(ST7735_COLOR_WHITE);
}
```

不要在周期任务中重复调用 `St7735_init()`。

## 颜色

颜色采用 RGB565（16 位）格式。模块预定义了常用颜色：

```c
ST7735_COLOR_BLACK
ST7735_COLOR_WHITE
ST7735_COLOR_RED
ST7735_COLOR_GREEN
ST7735_COLOR_BLUE
```

## 基础绘制接口

```c
St7735_fillScreen(color);
```

用指定颜色填满全屏，适合页面切换或初始清屏。

```c
St7735_fillRect(x, y, width, height, color);
```

填充一个局部矩形；超出屏幕的区域会自动裁剪。刷新动态文本前，应使用它清除旧文本区域，避免旧字符残留。

```c
St7735_drawPixel(x, y, color);
```

绘制一个像素，适合少量自定义图形，不适合频繁绘制大量像素。

## 英文字符接口

```c
St7735_drawChar(x, y, character, color, scale);
St7735_drawString(x, y, text, color, scale);
```

支持可打印 ASCII 字符（空格到 `~`）。字体基础尺寸为 5×7 像素；`scale=1U` 为原始大小，`scale=2U` 为两倍大小。文字为透明绘制，仅写入字形像素，不会自动覆盖背景。

```c
St7735_drawChar(4U, 8U, 'A', ST7735_COLOR_BLUE, 2U);
St7735_drawString(4U, 32U, "hello world", ST7735_COLOR_BLUE, 2U);
```

数值后的 `U` 表示无符号整数字面量，例如 `4U` 等同于无符号整数 4；这是嵌入式 C 中与 `uint16_t`、`uint8_t` 参数保持一致的常用写法。

## 动态参数示例

先初始化一次；随后在参数改变或固定刷新周期中，仅清除并重绘对应行。

```c
#include <stdio.h>
#include "Screen/st7735.h"

static void Display_update(uint16_t speed, uint8_t curFunc)
{
    char text[16];

    snprintf(text, sizeof(text), "speed:%u", speed);
    St7735_fillRect(0U, 8U, 128U, 16U, ST7735_COLOR_WHITE);
    St7735_drawString(4U, 8U, text, ST7735_COLOR_BLUE, 2U);

    snprintf(text, sizeof(text), "cur_func:%u", curFunc);
    St7735_fillRect(0U, 32U, 128U, 16U, ST7735_COLOR_WHITE);
    St7735_drawString(4U, 32U, text, ST7735_COLOR_BLUE, 2U);
}
```

上例的两行区域高度为 16 像素，足以覆盖 `scale=2U` 的 14 像素字高。对于更大的字形，应同步增大清除区域的高度和宽度。

## 注意事项

- 请先调用 `St7735_init()`，再调用其它绘制接口。
- 透明文字不会擦除旧内容；动态文字必须先调用 `St7735_fillRect()` 清理旧区域。
- `St7735_drawString()` 不自动换行；文本超过屏幕右边界时停止绘制。
- 不要在中断服务函数中进行整屏填充或大量文字绘制，SPI 传输会占用较长时间。
