# LP-MSPM0G3507 引脚表

| 资源 | MCU 引脚 | SysConfig 实例 | 配置 | 说明 |
| --- | --- | --- | --- | --- |
| LED1 | PA0 | `GPIO_LED1` | GPIO 输出，初始低电平 | 红色用户 LED，开漏 IO；需保持 J19 上拉配置，J4 安装时连接 LED。 |
| LED2 蓝 | PB22 | `GPIO_LED2_BLUE` | GPIO 输出，初始低电平 | RGB LED2 蓝色通道，J5 安装时连接。 |
| LED2 红 | PB26 | `GPIO_LED2_RED` | GPIO 输出，初始低电平 | RGB LED2 红色通道，J6 安装时连接。 |
| LED2 绿 | PB27 | `GPIO_LED2_GREEN` | GPIO 输出，初始低电平 | RGB LED2 绿色通道，J7 安装时连接。 |
| S1 | PA18 | `GPIO_SWITCH_S1` | GPIO 输入，内部下拉 | BSL 调用按键。J8 接通时，R14（47 kΩ）使空闲电平为低；按下 S1 将 PA18 接至 3.3 V，因此为高电平有效。J8 断开时 S1 不会连接到 PA18。 |
| S2 | PB21 | `GPIO_SWITCH_S2` | GPIO 输入，内部上拉 | 按下接地。 |

## TB6612FNG 电机控制

| TB6612FNG 信号 | MCU 引脚 | LaunchPad 接口 | SysConfig 实例 | 配置与初始状态 |
| --- | --- | --- | --- | --- |
| PWMA（左轮） | PA28 | J4 | `PWM_MOTOR` / TIMG7 CCP0 | 20 kHz、有效高、初始 0% 占空比。 |
| PWMB（右轮） | PA31 | J4 | `PWM_MOTOR` / TIMG7 CCP1 | 与 PWMA 同周期、占空比独立，初始 0%。 |
| AIN1 | PB4 | J4 | `GPIO_TB6612.AIN1` | 推挽输出，初始低。 |
| AIN2 | PB12 | J4 | `GPIO_TB6612.AIN2` | 推挽输出，初始低。 |
| BIN1 | PB6 | J2 | `GPIO_TB6612.BIN1` | 推挽输出，初始低。 |
| BIN2 | PB7 | J2 | `GPIO_TB6612.BIN2` | 推挽输出，初始低。 |
| STBY | PB0 | J2 | `GPIO_TB6612.STBY` | 推挽输出，初始低；电机驱动初始化完成后才允许置高。 |

PA28/PA31 在 MSPM0 SDK 2.11 的 LP-MSPM0G3507 SysConfig 中映射为
`TIMG7_CCP0/TIMG7_CCP1`。两路 PWM 使用同一个计数器，因此频率相同，但各自的
比较值可独立改变占空比。

## MG310 编码器

| 编码器信号 | MCU 引脚 | LaunchPad 接口 | SysConfig 实例 | 配置 |
| --- | --- | --- | --- | --- |
| 左编码器 A 相 | PB8 | J1 | `GPIO_ENCODER_LEFT.PHASE_A` | GPIO 输入、无内部上下拉、双边沿中断。 |
| 左编码器 B 相 | PB9 | J1 | `GPIO_ENCODER_LEFT.PHASE_B` | GPIO 输入、无内部上下拉、双边沿中断。 |
| 右编码器 A 相 | PA29 | J12 QEI | `QEI_RIGHT` / TIMG8 CCP0 | 硬件 QEI Phase A。 |
| 右编码器 B 相 | PA30 | J12 QEI | `QEI_RIGHT` / TIMG8 CCP1 | 硬件 QEI Phase B。 |
| 右编码器 Index | PB14 | J12 QEI | 未配置 | MG310 只有 A/B 两相，因此保持空闲。 |

左编码器 PB8/PB9 共用 GPIOB 中断，优先级为 1。后续中断服务程序必须在每次
任一边沿到来时读取 A/B 当前状态并执行四相状态表解码，不能采用按键消抖延时。
右编码器使用 TIMG8 两输入 QEI，计数装载值为 65535，不启用 Index 或 Hall 模式。

## 复用与电气约束

- PB0、PB6、PB7、PB8、PB9 已分配给电机控制和编码器，SPI1 的相应复用功能不可再用；这是当前方案的有意取舍。
- PA28/PA31 已被 TIMG7 PWM 占用，PA29/PA30 已被 TIMG8 QEI 占用，不能同时分配给其他外设。
- TB6612FNG `VCC` 和两个编码器由 LaunchPad `3V3` 供电；电机动力只能由电池接 TB6612FNG `VM`，不得由 LaunchPad 供电。
- 电池负极、TB6612FNG GND、LaunchPad GND 和两个编码器 GND 必须共地。
- MG310 霍尔版与 GMR 版 6P 插头的编码器 VCC/GND、A/B 排列不同，接线前必须核对实物版本。

来源：TI 《MSPM0G3507 LaunchPad 开发套件 (LP-MSPM0G3507)》用户指南
ZHCUAV3D（英文版 SLAU873）、MSPM0 SDK 2.11 SysConfig 引脚映射，以及已确认的
《MSPM0G3507 LaunchPad + TB6612FNG + 两个 MG310 编码电机：接线确认》。
