#include "screen_dma_test.h"
#include "Screen/st7735.h"

#define UPDATE_DIVIDER_MASK (0xFFU)

volatile uint32_t gScreenDmaTestMainIterations;
volatile uint32_t gScreenDmaTestBusyIterations;
volatile uint32_t gScreenDmaTestValueUpdates;
volatile uint32_t gScreenDmaTestSubmittedFrames;
volatile uint16_t gScreenDmaTestLatestSpeed;
volatile uint16_t gScreenDmaTestSubmittedSpeed;
volatile uint8_t gScreenDmaTestLatestFunction;
volatile uint8_t gScreenDmaTestSubmittedFunction;

static uint32_t gUpdateDivider;
static bool gSpeedDirty;
static bool gFunctionDirty;

static void formatSpeed(char text[10], uint16_t speed)
{
    static const char prefix[] = "speed:";
    uint8_t index;

    for (index = 0U; index < 6U; ++index) {
        text[index] = prefix[index];
    }
    text[6] = (char)('0' + ((speed / 100U) % 10U));
    text[7] = (char)('0' + ((speed / 10U) % 10U));
    text[8] = (char)('0' + (speed % 10U));
    text[9] = '\0';
}

static void formatFunction(char text[12], uint8_t function)
{
    static const char prefix[] = "cur_func:";
    uint8_t index;

    for (index = 0U; index < 9U; ++index) {
        text[index] = prefix[index];
    }
    text[9] = (char)('0' + ((function / 10U) % 10U));
    text[10] = (char)('0' + (function % 10U));
    text[11] = '\0';
}

static void updateLatestValues(void)
{
    gScreenDmaTestLatestSpeed =
        (uint16_t)((gScreenDmaTestLatestSpeed + 1U) % 1000U);
    gScreenDmaTestLatestFunction =
        (uint8_t)((gScreenDmaTestLatestFunction + 1U) % 100U);
    gSpeedDirty = true;
    gFunctionDirty = true;
    ++gScreenDmaTestValueUpdates;
}

static void submitLatestFrame(void)
{
    char speedText[10];
    char functionText[12];
    bool speedSubmitted = !gSpeedDirty;
    bool functionSubmitted = !gFunctionDirty;

    formatSpeed(speedText, gScreenDmaTestLatestSpeed);
    formatFunction(functionText, gScreenDmaTestLatestFunction);

    if (gSpeedDirty &&
        St7735_fillRect(4U, 4U, 98U, 14U, ST7735_COLOR_WHITE) &&
        St7735_drawString(4U, 4U, speedText, ST7735_COLOR_BLUE,
                          ST7735_COLOR_WHITE, 2U)) {
        gScreenDmaTestSubmittedSpeed = gScreenDmaTestLatestSpeed;
        gSpeedDirty = false;
        speedSubmitted = true;
    }

    if (gFunctionDirty &&
        St7735_fillRect(4U, 22U, 120U, 14U, ST7735_COLOR_WHITE) &&
        St7735_drawString(4U, 22U, functionText, ST7735_COLOR_BLUE,
                          ST7735_COLOR_WHITE, 2U)) {
        gScreenDmaTestSubmittedFunction = gScreenDmaTestLatestFunction;
        gFunctionDirty = false;
        functionSubmitted = true;
    }

    if (speedSubmitted && functionSubmitted) {
        ++gScreenDmaTestSubmittedFrames;
    }
}

void ScreenDmaTest_init(void)
{
    St7735_init();

    gScreenDmaTestMainIterations = 0U;
    gScreenDmaTestBusyIterations = 0U;
    gScreenDmaTestValueUpdates = 0U;
    gScreenDmaTestSubmittedFrames = 0U;
    gScreenDmaTestLatestSpeed = 0U;
    gScreenDmaTestSubmittedSpeed = 0U;
    gScreenDmaTestLatestFunction = 0U;
    gScreenDmaTestSubmittedFunction = 0U;
    gUpdateDivider = 0U;
    gSpeedDirty = true;
    gFunctionDirty = true;

    (void)St7735_fillScreen(ST7735_COLOR_WHITE);
}

void ScreenDmaTest_run(void)
{
    ++gScreenDmaTestMainIterations;
    St7735_process();

    if (St7735_isBusy()) {
        ++gScreenDmaTestBusyIterations;
    }

    ++gUpdateDivider;
    if ((gUpdateDivider & UPDATE_DIVIDER_MASK) == 0U) {
        updateLatestValues();
    }

    if (!St7735_isBusy() && (gSpeedDirty || gFunctionDirty)) {
        submitLatestFrame();
    }
}
