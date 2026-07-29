#include "Config/build_config.h"

#if BOARD_IO_TEST_MODE
#include "Tests/board_io_test.h"
#else
#include "app_main.h"
#endif

int main(void)
{
#if BOARD_IO_TEST_MODE
    BoardIoTest_init();
#else
    AppMain_init();
#endif

    while (1) {
#if BOARD_IO_TEST_MODE
        BoardIoTest_run();
#else
        AppMain_run();
#endif
    }
}
