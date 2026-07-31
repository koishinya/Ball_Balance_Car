#include "motor_s2_test.h"
#include "Motor/motor.h"
#include "ti_msp_dl_config.h"

/* 50% duty cycle; PWM_MOTOR is configured for 10 kHz in SysConfig. */
#define MOTOR_TEST_SPEED (PWM_PERIOD / 2)

void MotorS2Test_init(void)
{
    SYSCFG_DL_init();
    Motor_Init();
    DL_TimerA_startCounter(PWM_MOTOR_INST);
}

void MotorS2Test_run(void)
{
    /* S2 (PB21) uses the internal pull-up: LOW means pressed. */
    bool s2Pressed = (DL_GPIO_readPins(GPIO_SWITCH_S2_PORT,
                                       GPIO_SWITCH_S2_S2_PIN) == 0U);

    if (s2Pressed) {
        Motor_SetSpeed(MOTOR_TEST_SPEED, MOTOR_TEST_SPEED);
    } else {
        /* AT8236: IN1 = IN2 = HIGH, actively brakes both motors. */
        Motor_Brake();
    }
}
