#include "app_main.h"
#include "ti_msp_dl_config.h"

void AppMain_init(void)
{
    SYSCFG_DL_init();
}

void AppMain_run(void)
{
    /* Formal application scheduling belongs here. */
    __asm(" nop");
}
