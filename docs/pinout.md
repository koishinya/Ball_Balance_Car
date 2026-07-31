# LP-MSPM0G3507 引脚表

本文以当前 `Ball_Balance_Car/Ball_Balance_Car.syscfg` 生成的配置为准。未在表中列出的引脚未由当前工程分配，外接模块的实际信号含义应与接线图及应用代码保持一致。

## 板载 I/O 与时钟

| 资源 | MCU 引脚 | SysConfig 实例 | 当前配置 |
| --- | --- | --- | --- |
| LED1 | PA0 | `GPIO_LED1` | GPIO 输出，初始化为低电平。 |
| LED2 蓝 | PB22 | `GPIO_LED2_BLUE` | GPIO 输出，初始化为低电平。 |
| LED2 红 | PB26 | `GPIO_LED2_RED` | GPIO 输出，初始化为低电平。 |
| LED2 绿 | PB27 | `GPIO_LED2_GREEN` | GPIO 输出，初始化为低电平。 |
| S1 | PA18 | `GPIO_SWITCH_S1` | GPIO 输入，内部下拉。 |
| S2 | PB21 | `GPIO_SWITCH_S2` | GPIO 输入，内部上拉。 |
| HFXIN | PA5 | HFXT | 40 MHz 外部高速晶振输入。 |
| HFXOUT | PA6 | HFXT | 40 MHz 外部高速晶振输出。 |

## 通信与屏幕

| 信号 | MCU 引脚 | SysConfig 实例 | 当前配置 |
| --- | --- | --- | --- |
| UART0 TX | PA10 | `UART_0` | 115200 baud、8N1、仅发送。 |
| SPI 屏幕 SCLK | PA11 | `SPI_Screen` | SPI0 时钟，Mode 0，1 MHz。 |
| SPI 屏幕 PICO/MOSI | PB17 | `SPI_Screen` | SPI0 控制器数据输出，Mode 0，1 MHz。 |
| LCD CS | PB1 | `GPIO_LCD.LCD_CS` | GPIO 输出，初始化为高电平。 |
| LCD DC | PB20 | `GPIO_LCD.LCD_DC` | GPIO 输出，初始化为高电平。 |
| LCD RES | PB13 | `GPIO_LCD.LCD_RES` | GPIO 输出，初始化为高电平。 |

当前 SysConfig 未配置 UART0 RX、SPI MISO 或硬件片选；若外接屏幕需要这些信号，应先在 SysConfig 中分配并重新生成。

## PWM 输出

| 通道 | MCU 引脚 | SysConfig 实例 | 当前配置 |
| --- | --- | --- | --- |
| PWM C0 | PA8 | `PWM_MOTOR` / TIMA0 CCP0 | 边沿对齐 PWM。 |
| PWM C1 | PA22 | `PWM_MOTOR` / TIMA0 CCP1 | 边沿对齐 PWM。 |
| PWM C2 | PA15 | `PWM_MOTOR` / TIMA0 CCP2 | 边沿对齐 PWM。 |
| PWM C3 | PB24 | `PWM_MOTOR` / TIMA0 CCP3 | 边沿对齐 PWM。 |

四路 PWM 共用 TIMA0 的计数周期，时钟为 80 MHz、分频为 1、周期计数为 8000，对应 10 kHz。生成代码将四个比较值初始化为 8000，且输出初始值为低电平；实际占空比与外接设备语义由应用代码设置。

## 编码器 GPIO 输入

| 信号 | MCU 引脚 | SysConfig 实例 | 当前配置 |
| --- | --- | --- | --- |
| 左编码器 A | PB19 | `GPIO_ENCODER_LEFT.PHASE_AL` | GPIO 输入、无内部上下拉、双边沿 GPIOB 中断。 |
| 左编码器 B | PB18 | `GPIO_ENCODER_LEFT.PHASE_BL` | GPIO 输入、无内部上下拉。 |
| 右编码器 A | PA24 | `GPIO_ENCODER_RIGHT.PHASE_AR` | GPIO 输入、无内部上下拉、双边沿 GPIOA 中断。 |
| 右编码器 B | PA17 | `GPIO_ENCODER_RIGHT.PHASE_BR` | GPIO 输入、无内部上下拉。 |

当前工程未配置硬件 QEI。中断源为 PB19 和 PA24，优先级均为 1；如需对两相信号做正交解码，应用中断处理程序应读取同组 A/B 当前电平并完成状态机解码。

## 复用约束

- PA5/PA6 用于 40 MHz HFXT，不能作为普通 GPIO 使用。
- PA8、PA15、PA22、PB24 已由 TIMA0 PWM 占用。
- PA10 用于 UART0 TX；PA11、PB17 用于 SPI0 屏幕接口。
- PB1、PB13、PB20 用作 LCD 控制 GPIO；PB18、PB19、PA17、PA24 用作编码器输入。

变更引脚前应以 `Ball_Balance_Car/Ball_Balance_Car.syscfg` 为唯一来源更新配置并重新生成；不要手动修改生成的 `ti_msp_dl_config.c/.h`。
