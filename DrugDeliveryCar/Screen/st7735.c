#include "st7735.h"
#include "ti_msp_dl_config.h"

#define CMD_SWRESET (0x01U)
#define CMD_SLPOUT  (0x11U)
#define CMD_NORON   (0x13U)
#define CMD_INVOFF  (0x20U)
#define CMD_DISPON  (0x29U)
#define CMD_CASET   (0x2AU)
#define CMD_RASET   (0x2BU)
#define CMD_RAMWR   (0x2CU)
#define CMD_MADCTL  (0x36U)
#define CMD_COLMOD  (0x3AU)

/* 5 columns per printable ASCII character, from space (0x20) through '~'. */
static const uint8_t gFont5x7[][5] = {
    {0,0,0,0,0},{0,0,95,0,0},{0,7,0,7,0},{20,127,20,127,20},{36,42,127,42,18},{35,19,8,100,98},{54,73,85,34,80},{0,5,3,0,0},
    {0,28,34,65,0},{0,65,34,28,0},{20,8,62,8,20},{8,8,62,8,8},{0,80,48,0,0},{8,8,8,8,8},{0,96,96,0,0},{32,16,8,4,2},
    {62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},{24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},
    {54,73,73,73,54},{6,73,73,41,30},{0,54,54,0,0},{0,86,54,0,0},{8,20,34,65,0},{20,20,20,20,20},{0,65,34,20,8},{2,1,81,9,6},
    {50,73,121,65,62},{126,17,17,17,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},
    {127,8,8,8,127},{0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},{127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},
    {127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},{63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},
    {99,20,8,20,99},{3,4,120,4,3},{97,81,73,69,67},{0,127,65,65,0},{2,4,8,16,32},{0,65,65,127,0},{4,2,1,2,4},{64,64,64,64,64},
    {0,1,2,4,0},{32,84,84,84,120},{127,72,68,68,56},{56,68,68,68,32},{56,68,68,72,127},{56,84,84,84,24},{8,126,9,1,2},{12,82,82,82,62},
    {127,8,4,4,120},{0,68,125,64,0},{32,64,68,61,0},{127,16,40,68,0},{0,65,127,64,0},{124,4,24,4,120},{124,8,4,4,120},{56,68,68,68,56},
    {124,20,20,20,8},{8,20,20,24,124},{124,8,4,4,8},{72,84,84,84,32},{4,63,68,64,32},{60,64,64,32,124},{28,32,64,32,28},{60,64,48,64,60},
    {68,40,16,40,68},{12,80,80,80,60},{68,100,84,76,68},{0,8,54,65,0},{0,0,127,0,0},{0,65,54,8,0},{16,8,8,16,8}
};

static void delayMilliseconds(uint32_t milliseconds)
{
    while (milliseconds-- != 0U) {
        delay_cycles(CPUCLK_FREQ / 1000U);
    }
}

static void writeByte(uint8_t value)
{
    DL_SPI_transmitDataBlocking8(SPI_Screen_INST, value);
}

static void writeCommand(uint8_t command)
{
    DL_GPIO_clearPins(GPIO_LCD_PORT, GPIO_LCD_LCD_DC_PIN);
    writeByte(command);
}

static void writeData(const uint8_t *data, uint32_t length)
{
    DL_GPIO_setPins(GPIO_LCD_PORT, GPIO_LCD_LCD_DC_PIN);
    while (length-- != 0U) {
        writeByte(*data++);
    }
}

static void writeCommandWithData(uint8_t command, const uint8_t *data,
                                 uint32_t length)
{
    writeCommand(command);
    if (length != 0U) {
        writeData(data, length);
    }
}

static void setAddressWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    uint8_t columnRange[] = {(uint8_t)(x0 >> 8U), (uint8_t)x0,
                             (uint8_t)(x1 >> 8U), (uint8_t)x1};
    uint8_t rowRange[] = {(uint8_t)(y0 >> 8U), (uint8_t)y0,
                          (uint8_t)(y1 >> 8U), (uint8_t)y1};

    writeCommandWithData(CMD_CASET, columnRange, sizeof(columnRange));
    writeCommandWithData(CMD_RASET, rowRange, sizeof(rowRange));
    writeCommand(CMD_RAMWR);
}

void St7735_init(void)
{
    static const uint8_t frameControl[] = {0x01U, 0x2CU, 0x2DU};
    static const uint8_t frameControl3[] = {0x01U, 0x2CU, 0x2DU, 0x01U, 0x2CU, 0x2DU};
    static const uint8_t inversionControl[] = {0x07U};
    static const uint8_t powerControl1[] = {0xA2U, 0x02U, 0x84U};
    static const uint8_t powerControl2[] = {0xC5U};
    static const uint8_t powerControl3[] = {0x0AU, 0x00U};
    static const uint8_t powerControl4[] = {0x8AU, 0x2AU};
    static const uint8_t powerControl5[] = {0x8AU, 0xEEU};
    static const uint8_t vcomControl[] = {0x0EU};
    static const uint8_t colorMode[] = {0x05U};
    /* This panel needs RGB order; BGR would swap red and blue. */
    static const uint8_t memoryAccessControl[] = {0xC0U};
    static const uint8_t gammaPositive[] = {0x02U,0x1CU,0x07U,0x12U,0x37U,0x32U,0x29U,0x2DU,0x29U,0x25U,0x2BU,0x39U,0x00U,0x01U,0x03U,0x10U};
    static const uint8_t gammaNegative[] = {0x03U,0x1DU,0x07U,0x06U,0x2EU,0x2CU,0x29U,0x2DU,0x2EU,0x2EU,0x37U,0x3FU,0x00U,0x00U,0x02U,0x10U};

    SYSCFG_DL_init();
    DL_GPIO_setPins(GPIO_LCD_PORT, GPIO_LCD_LCD_CS_PIN | GPIO_LCD_LCD_DC_PIN);
    DL_GPIO_clearPins(GPIO_LCD_PORT, GPIO_LCD_LCD_RES_PIN);
    delayMilliseconds(20U);
    DL_GPIO_setPins(GPIO_LCD_PORT, GPIO_LCD_LCD_RES_PIN);
    delayMilliseconds(150U);
    DL_GPIO_clearPins(GPIO_LCD_PORT, GPIO_LCD_LCD_CS_PIN);
    writeCommand(CMD_SWRESET); delayMilliseconds(150U);
    writeCommand(CMD_SLPOUT); delayMilliseconds(500U);
    writeCommandWithData(0xB1U, frameControl, sizeof(frameControl));
    writeCommandWithData(0xB2U, frameControl, sizeof(frameControl));
    writeCommandWithData(0xB3U, frameControl3, sizeof(frameControl3));
    writeCommandWithData(0xB4U, inversionControl, sizeof(inversionControl));
    writeCommandWithData(0xC0U, powerControl1, sizeof(powerControl1));
    writeCommandWithData(0xC1U, powerControl2, sizeof(powerControl2));
    writeCommandWithData(0xC2U, powerControl3, sizeof(powerControl3));
    writeCommandWithData(0xC3U, powerControl4, sizeof(powerControl4));
    writeCommandWithData(0xC4U, powerControl5, sizeof(powerControl5));
    writeCommandWithData(0xC5U, vcomControl, sizeof(vcomControl));
    writeCommand(CMD_INVOFF);
    writeCommandWithData(CMD_MADCTL, memoryAccessControl, sizeof(memoryAccessControl));
    writeCommandWithData(CMD_COLMOD, colorMode, sizeof(colorMode));
    writeCommandWithData(0xE0U, gammaPositive, sizeof(gammaPositive));
    writeCommandWithData(0xE1U, gammaNegative, sizeof(gammaNegative));
    writeCommand(CMD_NORON); delayMilliseconds(10U);
    writeCommand(CMD_DISPON); delayMilliseconds(100U);
}

void St7735_fillScreen(uint16_t color)
{
    St7735_fillRect(0U, 0U, ST7735_WIDTH, ST7735_HEIGHT, color);
}

void St7735_fillRect(uint16_t x, uint16_t y, uint16_t width, uint16_t height,
                     uint16_t color)
{
    uint32_t pixelCount;
    uint8_t data[] = {(uint8_t)(color >> 8U), (uint8_t)color};

    if ((width == 0U) || (height == 0U) || (x >= ST7735_WIDTH) ||
        (y >= ST7735_HEIGHT)) {
        return;
    }
    if (width > (ST7735_WIDTH - x)) {
        width = ST7735_WIDTH - x;
    }
    if (height > (ST7735_HEIGHT - y)) {
        height = ST7735_HEIGHT - y;
    }
    pixelCount = (uint32_t)width * height;
    setAddressWindow(x, y, (uint16_t)(x + width - 1U),
                     (uint16_t)(y + height - 1U));
    DL_GPIO_setPins(GPIO_LCD_PORT, GPIO_LCD_LCD_DC_PIN);
    while (pixelCount-- != 0U) {
        writeData(data, sizeof(data));
    }
}

void St7735_drawRleImage(uint16_t x, uint16_t y, uint16_t width,
                          uint16_t height, const uint16_t *palette,
                          const uint8_t *rleData, uint32_t rleLength)
{
    uint16_t imageX = 0U;
    uint16_t imageY = 0U;
    uint32_t index = 0U;

    if ((width == 0U) || (height == 0U) || (palette == 0) ||
        (rleData == 0)) {
        return;
    }
    while ((index < rleLength) && (imageY < height)) {
        uint8_t entry = rleData[index++];
        uint16_t runLength = (uint16_t)(entry >> 4U);

        if (runLength == 0U) {
            runLength = 16U;
        }
        if (runLength > (width - imageX)) {
            runLength = width - imageX;
        }
        St7735_fillRect((uint16_t)(x + imageX), (uint16_t)(y + imageY),
                        runLength, 1U, palette[entry & 0x0FU]);
        imageX = (uint16_t)(imageX + runLength);
        if (imageX == width) {
            imageX = 0U;
            ++imageY;
        }
    }
}

void St7735_drawPixel(uint16_t x, uint16_t y, uint16_t color)
{
    uint8_t data[] = {(uint8_t)(color >> 8U), (uint8_t)color};

    if ((x >= ST7735_WIDTH) || (y >= ST7735_HEIGHT)) {
        return;
    }
    setAddressWindow(x, y, x, y);
    writeData(data, sizeof(data));
}

void St7735_drawChar(uint16_t x, uint16_t y, char character, uint16_t color,
                     uint8_t scale)
{
    uint8_t column;
    uint8_t row;
    uint8_t dx;
    uint8_t dy;
    const uint8_t *glyph;

    if ((scale == 0U) || (character < ' ') || (character > '~')) {
        return;
    }
    glyph = gFont5x7[(uint8_t)character - (uint8_t)' '];
    for (column = 0U; column < 5U; ++column) {
        for (row = 0U; row < 7U; ++row) {
            if ((glyph[column] & (1U << row)) != 0U) {
                for (dx = 0U; dx < scale; ++dx) {
                    for (dy = 0U; dy < scale; ++dy) {
                        St7735_drawPixel((uint16_t)(x + (column * scale) + dx),
                                         (uint16_t)(y + (row * scale) + dy), color);
                    }
                }
            }
        }
    }
}

void St7735_drawString(uint16_t x, uint16_t y, const char *text, uint16_t color,
                       uint8_t scale)
{
    if ((text == 0) || (scale == 0U)) {
        return;
    }
    while (*text != '\0') {
        St7735_drawChar(x, y, *text++, color, scale);
        x = (uint16_t)(x + (5U * scale) + 1U);
        if (x >= ST7735_WIDTH) {
            break;
        }
    }
}
