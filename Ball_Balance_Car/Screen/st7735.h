#ifndef ST7735_H
#define ST7735_H

#include <stdbool.h>
#include <stdint.h>

#define ST7735_WIDTH  (128U)
#define ST7735_HEIGHT (160U)
#define ST7735_TEXT_MAX_LENGTH (20U)

#define ST7735_COLOR_BLACK (0x0000U)
#define ST7735_COLOR_BLUE  (0x001FU)
#define ST7735_COLOR_GREEN (0x07E0U)
#define ST7735_COLOR_RED   (0xF800U)
#define ST7735_COLOR_WHITE (0xFFFFU)

void St7735_init(void);
bool St7735_fillScreen(uint16_t color);
bool St7735_fillRect(uint16_t x, uint16_t y, uint16_t width, uint16_t height,
                     uint16_t color);
bool St7735_drawRleImage(uint16_t x, uint16_t y, uint16_t width,
                         uint16_t height, const uint16_t *palette,
                         const uint8_t *rleData, uint32_t rleLength);
bool St7735_drawPixel(uint16_t x, uint16_t y, uint16_t color);
bool St7735_drawChar(uint16_t x, uint16_t y, char character,
                     uint16_t foreground, uint16_t background, uint8_t scale);
bool St7735_drawString(uint16_t x, uint16_t y, const char *text,
                       uint16_t foreground, uint16_t background, uint8_t scale);
void St7735_process(void);
bool St7735_isBusy(void);

#endif
