#ifndef ENCODER_H
#define ENCODER_H

#include <stdint.h>

/* HG310: 500 pulses per revolution; A-phase double-edge decoding is 2x. */
#define ENCODER_PPR                (500U)
#define ENCODER_COUNTS_PER_REV     (1000U)

typedef struct {
    int32_t left;
    int32_t right;
} encoder_counts_t;

/* Call after SYSCFG_DL_init(), before enabling global interrupts. */
void Encoder_Init(void);

/* Atomically capture the left and right cumulative counts. */
void Encoder_Read(encoder_counts_t *counts);

/* Atomically clear both cumulative counts. */
void Encoder_Reset(void);

#endif /* ENCODER_H */
