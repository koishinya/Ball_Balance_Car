#ifndef BUILD_CONFIG_H
#define BUILD_CONFIG_H

/*
 * Set to 1 for board I/O, 2 for LCD color cycling, 3 for LCD picture,
 * 4 for the LCD DMA stress test, or 0 for the application.
 */
#ifndef BOARD_IO_TEST_MODE
#define BOARD_IO_TEST_MODE (3)
#endif

#endif
