#include "Config/build_config.h"

#if BOARD_IO_TEST_MODE == 21
#include "Tests/motor_s2_test.h"
#elif BOARD_IO_TEST_MODE == 22
#include "Tests/encoder_uart_test.h"
#elif BOARD_IO_TEST_MODE == 23
#include "Tests/wheel_feedback_uart_test.h"
#else
#include "app_main.h"
#endif

int main(void)
{
#if BOARD_IO_TEST_MODE == 21
    MotorS2Test_init();
#elif BOARD_IO_TEST_MODE == 22
    EncoderUartTest_init();
#elif BOARD_IO_TEST_MODE == 23
    WheelFeedbackUartTest_init();
#else
    AppMain_init();
#endif

    while (1) {
#if BOARD_IO_TEST_MODE == 21
        MotorS2Test_run();
#elif BOARD_IO_TEST_MODE == 22
        EncoderUartTest_run();
#elif BOARD_IO_TEST_MODE == 23
        WheelFeedbackUartTest_run();
#else
        AppMain_run();
#endif
    }
}
