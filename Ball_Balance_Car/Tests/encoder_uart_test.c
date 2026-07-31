#include "encoder_uart_test.h"
#include "Comm/uart_comm.h"
#include "Motor/motor.h"
#include "ti_msp_dl_config.h"

/* CPU clock is 80 MHz; one report is sent every 10 ms. */
#define ENCODER_UART_REPORT_CYCLES (800000U)

static uint8_t readEncoderLevel(GPIO_Regs *port, uint32_t pin)
{
    return (DL_GPIO_readPins(port, pin) != 0U) ? 1U : 0U;
}

void EncoderUartTest_init(void)
{
    SYSCFG_DL_init();
    Motor_Init();
    UART_Comm_Init();
    UART_SendString_Debug("Encoder test 22: L(A,B) | R(A,B)\r\n");
}

void EncoderUartTest_run(void)
{
    uint8_t leftA = readEncoderLevel(GPIO_ENCODER_LEFT_PORT,
                                     GPIO_ENCODER_LEFT_PHASE_AL_PIN);
    uint8_t leftB = readEncoderLevel(GPIO_ENCODER_LEFT_PORT,
                                     GPIO_ENCODER_LEFT_PHASE_BL_PIN);
    uint8_t rightA = readEncoderLevel(GPIO_ENCODER_RIGHT_PORT,
                                      GPIO_ENCODER_RIGHT_PHASE_AR_PIN);
    uint8_t rightB = readEncoderLevel(GPIO_ENCODER_RIGHT_PORT,
                                      GPIO_ENCODER_RIGHT_PHASE_BR_PIN);

    UART_Printf_Debug("L A:%u B:%u | R A:%u B:%u\r\n",
                      (unsigned int)leftA, (unsigned int)leftB,
                      (unsigned int)rightA, (unsigned int)rightB);
    delay_cycles(ENCODER_UART_REPORT_CYCLES);
}
