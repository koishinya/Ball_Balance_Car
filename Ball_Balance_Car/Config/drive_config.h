#ifndef DRIVE_CONFIG_H
#define DRIVE_CONFIG_H

/*
 * Vehicle-direction calibration.
 *
 * Keep +1 when the electrical/encoder direction matches the vehicle forward
 * direction. Change only the affected item to -1 after the suspended-wheel
 * direction test.
 */
#define MOTOR_LEFT_POLARITY       (+1)
#define MOTOR_RIGHT_POLARITY      (+1)
#define ENCODER_LEFT_POLARITY     (+1)
#define ENCODER_RIGHT_POLARITY    (+1)

#if ((MOTOR_LEFT_POLARITY != 1) && (MOTOR_LEFT_POLARITY != -1))
#error "MOTOR_LEFT_POLARITY must be +1 or -1"
#endif

#if ((MOTOR_RIGHT_POLARITY != 1) && (MOTOR_RIGHT_POLARITY != -1))
#error "MOTOR_RIGHT_POLARITY must be +1 or -1"
#endif

#if ((ENCODER_LEFT_POLARITY != 1) && (ENCODER_LEFT_POLARITY != -1))
#error "ENCODER_LEFT_POLARITY must be +1 or -1"
#endif

#if ((ENCODER_RIGHT_POLARITY != 1) && (ENCODER_RIGHT_POLARITY != -1))
#error "ENCODER_RIGHT_POLARITY must be +1 or -1"
#endif

#endif /* DRIVE_CONFIG_H */
