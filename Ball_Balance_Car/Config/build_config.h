#ifndef BUILD_CONFIG_H
#define BUILD_CONFIG_H

/* Test modes: 21 for motor S2, 22 for encoder UART. */
#ifndef BOARD_IO_TEST_MODE
#define BOARD_IO_TEST_MODE (22)
#endif

/*
 * Hold S2 to drive both wheels with a positive vehicle-coordinate command.
 * Keep this low for the first direction check with the wheels suspended.
 */
#ifndef MOTOR_S2_TEST_PWM
#define MOTOR_S2_TEST_PWM (1200)
#endif

#endif
