#ifndef BUILD_CONFIG_H
#define BUILD_CONFIG_H

/* Test modes: 21 for motor S2, 22 for encoder count UART, 23 for wheel feedback UART. */
#ifndef BOARD_IO_TEST_MODE
#define BOARD_IO_TEST_MODE (23)
#endif

/* 仅供 BOARD_IO_TEST_MODE == 21 的悬空轮方向测试使用。 */
#ifndef MOTOR_S2_TEST_PWM
#define MOTOR_S2_TEST_PWM (1200)
#endif

#endif
