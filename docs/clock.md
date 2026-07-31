# 时钟配置

当前工程的时钟源文件为 [`Ball_Balance_Car.syscfg`](../Ball_Balance_Car/Ball_Balance_Car.syscfg)，不应手动修改 SysConfig 生成的 `ti_msp_dl_config.[ch]`。

## 当前配置

- 板载高速晶振：40 MHz，使用 PA5（HFXIN）和 PA6（HFXOUT）。
- CPU 主时钟：80 MHz。路径为 HFXT → SYSPLL → HSCLK/MCLK。
- UART0：使用 SysConfig 自动生成的 40 MHz 外设时钟，波特率保持 115200。

## 对测试程序的影响

`Tests/board_io_test.c` 使用 `delay_cycles()` 实现按键去抖。时钟从 32 MHz 提升至 80 MHz 后，保持约 20 ms 去抖时间所需的周期数由 `640000` 调整为 `1600000`。

修改时钟后，应在 `ticlang/` 目录重新执行 `gmake clean` 和 `gmake all`，并检查生成的 `ti_msp_dl_config.h` 中 `CPUCLK_FREQ` 是否为 `80000000`。
