# 电机 PWM 与正交编码器资源说明

本文记录 LP-MSPM0G3507、TB6612FNG 和两台 MG310 编码电机在当前工程中的
SysConfig 资源占用。配置源为 [`drug_delivery_car.syscfg`](../drug_delivery_car.syscfg)；
不要手动修改构建生成的 `ti_msp_dl_config.[ch]`。

## 资源总览

| 用途 | 外设或端口 | 引脚 | 生成实例 | 关键配置 |
| --- | --- | --- | --- | --- |
| 左轮 PWM / PWMA | TIMG7 CCP0 | PA28 | `PWM_MOTOR_INST` | 20 kHz，边沿对齐，有效高，初始 0%。 |
| 右轮 PWM / PWMB | TIMG7 CCP1 | PA31 | `PWM_MOTOR_INST` | 与左轮同频，占空比独立，初始 0%。 |
| 左轮方向 | GPIOB | PB4、PB12 | `GPIO_TB6612_*` | AIN1/AIN2，初始低。 |
| 右轮方向 | GPIOB | PB6、PB7 | `GPIO_TB6612_*` | BIN1/BIN2，初始低。 |
| 驱动待机 | GPIOB | PB0 | `GPIO_TB6612_STBY_PIN` | 初始低，初始化完成后由电机驱动显式置高。 |
| 左编码器 | GPIOB | PB8、PB9 | `GPIO_ENCODER_LEFT_*` | 两相输入、无上下拉、双边沿中断、优先级 1。 |
| 右编码器 | TIMG8 QEI | PA29、PA30 | `QEI_RIGHT_INST` | 两输入 QEI，装载值 65535，无 Index。 |

PB14 是 LaunchPad J12 的 QEI Index 引脚。MG310 仅提供 A/B 两相，因此本工程不
分配 PB14。当前引脚位置、接口和电气接法详见 [`pinout.md`](pinout.md)。

## PWM 时钟与更新方式

当前系统由板载 40 MHz HFXT 经 SYSPLL 产生 80 MHz MCLK。SysConfig 生成结果
确认 TIMG7 的 `PWM_MOTOR_INST_CLK_FREQ` 为 80 MHz，Divider 和 Prescaler 均为
1，PWM 周期计数为 4000：

```text
80,000,000 Hz / 4000 = 20,000 Hz
```

TIMG7 的 CCP0 和 CCP1 共用周期计数器，所以两台电机的 PWM 频率固定相同；两个
捕获比较通道具有独立比较值，可分别调节左右轮占空比。两个通道启用 Shadow
Load，并在零事件装载新比较值，后续控制代码应使用生成的通道索引更新比较值：

```c
PWM_MOTOR_INST
GPIO_PWM_MOTOR_C0_IDX
GPIO_PWM_MOTOR_C1_IDX
```

不要在业务代码中重复写死 `TIMG7`、CC0 或 CC1。改变系统时钟、分频或 PWM
周期后，必须重新生成并核对 `PWM_MOTOR_INST_CLK_FREQ` 和实际频率。

## 上电安全状态

`SYSCFG_DL_init()` 完成后具有以下状态：

- PWMA、PWMB 为 0% 占空比；
- AIN1、AIN2、BIN1、BIN2 均为低；
- STBY 为低，TB6612FNG 处于待机状态；
- 右编码器 TIMG8 已开始计数；
- 左编码器 PB8/PB9 已配置双边沿中断，但应用仍需显式启用对应 NVIC IRQ。

电机驱动模块初始化时应先保持 STBY 为低，设置方向和 0% PWM，最后才置高
STBY。停机或故障处理应优先拉低 STBY，并将两路 PWM 恢复为 0%。

## 右轮硬件 QEI

PA29/PA30 在 MSPM0 SDK 2.11 的 LP-MSPM0G3507 配置中实际映射为
`TIMG8_CCP0/TIMG8_CCP1`。QEI 使用两输入模式、不反相、不启用 Index 或 Hall
模式，计数范围为 0 到 65535，并在初始化后自动启动。

后续驱动代码应通过 `QEI_RIGHT_INST` 调用 TimerG DriverLib，例如读取计数器和
方向时使用 `DL_TimerG_getTimerCount()` 与 `DL_TimerG_getQEIDirection()`。16 位
计数会回绕，计算相邻采样差值时必须使用支持回绕的有符号差值方法。

当前未启用 QEI 中断。速度环可用固定周期任务读取计数差值；如后续需要累计超过
16 位的位置，再单独评估零/装载事件中断，不应直接修改生成文件。

## 左轮软件四倍频解码

PB8 与 PB9 的上升沿和下降沿都会产生 GPIOB 中断。每次中断应立即读取 A/B 两位
状态，以“旧状态 + 新状态”的 16 项状态表输出 `+1`、`-1` 或非法跳变 `0`，从而
实现四倍频正交解码。

应用代码需要：

1. 使用 `GPIO_ENCODER_LEFT_INT_IRQN` 启用 NVIC；
2. 在 GPIOB 对应中断处理程序中读取并清除 PB8/PB9 状态；
3. 使用 `GPIO_ENCODER_LEFT_PHASE_A_PIN` 和
   `GPIO_ENCODER_LEFT_PHASE_B_PIN`，不要重复写死引脚位；
4. 保持中断处理程序短小，不打印串口、不延时、不使用按键消抖逻辑；
5. 通过原子访问或短临界区向控制循环提供累计计数。

PB8/PB9 没有启用内部上下拉，依赖 MG310 编码器输出提供确定逻辑电平。若实测线束
较长或波形存在振铃，应先检查供电、共地和示波器波形，再决定是否增加外部整形、
滤波或上拉，不能用长软件消抖掩盖信号完整性问题。

## 复用和低功耗限制

- PB0、PB6、PB7、PB8、PB9 的 SPI1 复用功能已被有意占用，当前引脚方案不能再使用完整 SPI1 总线。
- PA28/PA31 已分配给 TIMG7 PWM；PA29/PA30 已分配给 TIMG8 QEI。
- SysConfig 提示 TIMG7 和 TIMG8 在 STOP/STANDBY 模式下不保留寄存器。当前工程未进入这些低功耗模式；将来若启用，必须在进入前保存、唤醒后恢复或重新初始化配置。
- SLEEP0 不涉及上述 STOP/STANDBY 丢失问题，但仍需根据最终控制调度验证定时器连续性。

## 电气与功率边界

- LaunchPad 3V3 只连接 TB6612FNG `VCC` 和编码器电源；电机动力电源接 TB6612FNG `VM`。
- 7.4 V 电池负极、TB6612FNG GND、LaunchPad GND 和两路编码器 GND 必须共地。
- 霍尔版与 GMR 版 MG310 的 6P 插头定义不同，尤其 VCC/GND 和 A/B 排列不同，接线前必须核对实物。
- MG310 标称堵转电流可能达到约 2 A，而 TB6612FNG 每通道平均额定电流为 1.2 A。本配置只证明逻辑资源和接线方案可实现，不证明驱动器能承受堵转、频繁急停或长期重载。
- 首次通电应从单轮、低占空比开始，并监测驱动器温升和电池电压跌落。

## 验证边界

本资源配置需要通过 SysConfig 生成、源码检查和 TI Arm Clang 构建。上述验证只能
证明实例、引脚、时钟和生成代码在当前工具链中一致；电机方向、编码器计数方向、
抗干扰能力、堵转电流和闭环控制效果仍须在接线完成的实车上验证。
