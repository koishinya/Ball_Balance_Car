#include "Config/build_config.h"

#if BOARD_IO_TEST_MODE == 1
#include "Tests/board_io_test.h"
#elif BOARD_IO_TEST_MODE == 2
#include "Tests/st7735_test.h"
#elif BOARD_IO_TEST_MODE == 3
#include "Tests/pic_test.h"
#elif BOARD_IO_TEST_MODE == 4
#include "Tests/screen_dma_test.h"
#else
#include "app_main.h"
#endif

int main(void)
{
#if BOARD_IO_TEST_MODE == 1
    BoardIoTest_init();
#elif BOARD_IO_TEST_MODE == 2
    St7735Test_init();
#elif BOARD_IO_TEST_MODE == 3
    PicTest_init();
#elif BOARD_IO_TEST_MODE == 4
    ScreenDmaTest_init();
#else
    AppMain_init();
#endif

    while (1) {
#if BOARD_IO_TEST_MODE == 1
        BoardIoTest_run();
#elif BOARD_IO_TEST_MODE == 2
        St7735Test_run();
#elif BOARD_IO_TEST_MODE == 3
        PicTest_run();
#elif BOARD_IO_TEST_MODE == 4
        ScreenDmaTest_run();
#else
        AppMain_run();
#endif
    }
}
