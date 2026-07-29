#include "Config/build_config.h"

#if BOARD_IO_TEST_MODE == 10
#include "Tests/st7735_test.h"
#elif BOARD_IO_TEST_MODE == 11
#include "Tests/pic_test.h"
#else
#include "app_main.h"
#endif

int main(void)
{
#if BOARD_IO_TEST_MODE == 10
    St7735Test_init();
#elif BOARD_IO_TEST_MODE == 11
    PicTest_init();
#else
    AppMain_init();
#endif

    while (1) {
#if BOARD_IO_TEST_MODE == 10
        St7735Test_run();
#elif BOARD_IO_TEST_MODE == 11
        PicTest_run();
#else
        AppMain_run();
#endif
    }
}
