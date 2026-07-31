#include "Config/build_config.h"

#if BOARD_IO_TEST_MODE == 01
#include "Tests/board_io_test.h"
#else
#include "app_main.h"
#endif

int main(void)
{
#if BOARD_IO_TEST_MODE == 01
    BoardIoTest_init();
#else
    AppMain_init();
#endif

    while (1) {
#if BOARD_IO_TEST_MODE == 01
        BoardIoTest_run();
#else
        AppMain_run();
#endif
    }
}
