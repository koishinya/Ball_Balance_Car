#include "screen_test.h"
#include "Screen/st7735.h"
#include "Screen/test_image.h"

void ScreenTest_init(void)
{
    St7735_init();
    St7735_fillScreen(ST7735_COLOR_WHITE);
    ScreenTestImage_draw(0U, 23U);
}

void ScreenTest_run(void)
{
    /* The static test image is drawn during initialization. */
}
