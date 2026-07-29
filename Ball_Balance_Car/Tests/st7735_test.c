#include "st7735_test.h"
#include "Screen/st7735.h"
#include "ti_msp_dl_config.h"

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

void St7735Test_init(void)
{
    St7735_init();
    gColorIndex = 0U;
    (void)St7735_fillScreen(gColorSequence[gColorIndex]);
}

void St7735Test_run(void)
{
    St7735_process();
    if (!St7735_isBusy()) {
        delayMilliseconds(2000U);
        gColorIndex = (uint8_t)((gColorIndex + 1U) % 3U);
        (void)St7735_fillScreen(gColorSequence[gColorIndex]);
    }
}
