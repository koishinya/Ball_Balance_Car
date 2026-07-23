#include "st7735_test.h"
#include "ti_msp_dl_config.h"

#define ST7735_WIDTH     (128U)
#define ST7735_HEIGHT    (160U)

#define ST7735_CMD_SWRESET (0x01U)
#define ST7735_CMD_SLPOUT  (0x11U)
#define ST7735_CMD_NORON   (0x13U)
#define ST7735_CMD_INVOFF  (0x20U)
#define ST7735_CMD_DISPON  (0x29U)
#define ST7735_CMD_CASET   (0x2AU)
#define ST7735_CMD_RASET   (0x2BU)
#define ST7735_CMD_RAMWR   (0x2CU)
#define ST7735_CMD_MADCTL  (0x36U)
#define ST7735_CMD_COLMOD  (0x3AU)
#define ST7735_CMD_FRMCTR1 (0xB1U)
#define ST7735_CMD_FRMCTR2 (0xB2U)
#define ST7735_CMD_FRMCTR3 (0xB3U)
#define ST7735_CMD_INVCTR  (0xB4U)
#define ST7735_CMD_PWCTR1  (0xC0U)
#define ST7735_CMD_PWCTR2  (0xC1U)
#define ST7735_CMD_PWCTR3  (0xC2U)
#define ST7735_CMD_PWCTR4  (0xC3U)
#define ST7735_CMD_PWCTR5  (0xC4U)
#define ST7735_CMD_VMCTR1  (0xC5U)
#define ST7735_CMD_GMCTRP1 (0xE0U)
#define ST7735_CMD_GMCTRN1 (0xE1U)

#define ST7735_COLOR_RED    (0xF800U)
#define ST7735_COLOR_YELLOW (0xFFE0U)
#define ST7735_COLOR_BLUE   (0x001FU)
#define ST7735_COLOR_GREEN  (0x07E0U)
#define ST7735_COLOR_BLACK  (0x0000U)
#define ST7735_COLOR_WHITE  (0xFFFFU)

#define ST7735_RESET_LOW_MS    (20U)
#define ST7735_RESET_SETTLE_MS (150U)
#define ST7735_SLEEP_OUT_MS    (500U)
#define ST7735_COLOR_HOLD_MS   (2000U)

static const uint16_t gColorSequence[] = {
    ST7735_COLOR_RED,
    ST7735_COLOR_GREEN,
    ST7735_COLOR_BLUE,
};

static uint8_t gColorIndex;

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

static void st7735SetAddressWindow(void)
{
    static const uint8_t columnRange[] = {0x00U, 0x00U, 0x00U, ST7735_WIDTH - 1U};
    static const uint8_t rowRange[] = {0x00U, 0x00U, 0x00U, ST7735_HEIGHT - 1U};

    writeCommandWithData(ST7735_CMD_CASET, columnRange, sizeof(columnRange));
    writeCommandWithData(ST7735_CMD_RASET, rowRange, sizeof(rowRange));
    writeCommand(ST7735_CMD_RAMWR);
}

static void st7735Initialize(void)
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
    static const uint8_t memoryAccessControl[] = {0xC8U};
    static const uint8_t gammaPositive[] = {0x02U, 0x1CU, 0x07U, 0x12U, 0x37U, 0x32U, 0x29U, 0x2DU, 0x29U, 0x25U, 0x2BU, 0x39U, 0x00U, 0x01U, 0x03U, 0x10U};
    static const uint8_t gammaNegative[] = {0x03U, 0x1DU, 0x07U, 0x06U, 0x2EU, 0x2CU, 0x29U, 0x2DU, 0x2EU, 0x2EU, 0x37U, 0x3FU, 0x00U, 0x00U, 0x02U, 0x10U};

    DL_GPIO_setPins(GPIO_LCD_PORT, GPIO_LCD_LCD_CS_PIN | GPIO_LCD_LCD_DC_PIN);
    DL_GPIO_clearPins(GPIO_LCD_PORT, GPIO_LCD_LCD_RES_PIN);
    delayMilliseconds(ST7735_RESET_LOW_MS);
    DL_GPIO_setPins(GPIO_LCD_PORT, GPIO_LCD_LCD_RES_PIN);
    delayMilliseconds(ST7735_RESET_SETTLE_MS);
    DL_GPIO_clearPins(GPIO_LCD_PORT, GPIO_LCD_LCD_CS_PIN);

    writeCommand(ST7735_CMD_SWRESET);
    delayMilliseconds(ST7735_RESET_SETTLE_MS);
    writeCommand(ST7735_CMD_SLPOUT);
    delayMilliseconds(ST7735_SLEEP_OUT_MS);
    writeCommandWithData(ST7735_CMD_FRMCTR1, frameControl, sizeof(frameControl));
    writeCommandWithData(ST7735_CMD_FRMCTR2, frameControl, sizeof(frameControl));
    writeCommandWithData(ST7735_CMD_FRMCTR3, frameControl3, sizeof(frameControl3));
    writeCommandWithData(ST7735_CMD_INVCTR, inversionControl, sizeof(inversionControl));
    writeCommandWithData(ST7735_CMD_PWCTR1, powerControl1, sizeof(powerControl1));
    writeCommandWithData(ST7735_CMD_PWCTR2, powerControl2, sizeof(powerControl2));
    writeCommandWithData(ST7735_CMD_PWCTR3, powerControl3, sizeof(powerControl3));
    writeCommandWithData(ST7735_CMD_PWCTR4, powerControl4, sizeof(powerControl4));
    writeCommandWithData(ST7735_CMD_PWCTR5, powerControl5, sizeof(powerControl5));
    writeCommandWithData(ST7735_CMD_VMCTR1, vcomControl, sizeof(vcomControl));
    writeCommand(ST7735_CMD_INVOFF);
    writeCommandWithData(ST7735_CMD_MADCTL, memoryAccessControl, sizeof(memoryAccessControl));
    writeCommandWithData(ST7735_CMD_COLMOD, colorMode, sizeof(colorMode));
    st7735SetAddressWindow();
    writeCommandWithData(ST7735_CMD_GMCTRP1, gammaPositive, sizeof(gammaPositive));
    writeCommandWithData(ST7735_CMD_GMCTRN1, gammaNegative, sizeof(gammaNegative));
    writeCommand(ST7735_CMD_NORON);
    delayMilliseconds(10U);
    writeCommand(ST7735_CMD_DISPON);
    delayMilliseconds(100U);
}

static void st7735FillScreen(uint16_t color)
{
    uint32_t pixelCount = ST7735_WIDTH * ST7735_HEIGHT;
    uint8_t highByte = (uint8_t)(color >> 8U);
    uint8_t lowByte = (uint8_t)color;

    st7735SetAddressWindow();
    DL_GPIO_setPins(GPIO_LCD_PORT, GPIO_LCD_LCD_DC_PIN);
    while (pixelCount-- != 0U) {
        writeByte(highByte);
        writeByte(lowByte);
    }
}

void St7735Test_init(void)
{
    SYSCFG_DL_init();
    st7735Initialize();
    gColorIndex = 0U;
}

void St7735Test_run(void)
{
    st7735FillScreen(gColorSequence[gColorIndex]);
    delayMilliseconds(ST7735_COLOR_HOLD_MS);
    gColorIndex = (uint8_t)((gColorIndex + 1U) %
                            (sizeof(gColorSequence) / sizeof(gColorSequence[0])));
}
