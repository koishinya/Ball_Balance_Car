# PWM 与编码器 GPIO 资源说明

本文记录当前工程中 `PWM_MOTOR` 和编码器 GPIO 的 SysConfig 资源占用。配置源为 [`Ball_Balance_Car.syscfg`](../Ball_Balance_Car/Ball_Balance_Car.syscfg)；不要手动修改构建生成的 `ti_msp_dl_config.[ch]`。

## 资源总览

| 用途 | 外设或端口 | 引脚 | 生成实例 | 关键配置 |
| --- | --- | --- | --- | --- |
| PWM C0 | TIMA0 CCP0 | PA8 | `PWM_MOTOR_INST` | 10 kHz、边沿对齐。 |
| PWM C1 | TIMA0 CCP1 | PA22 | `PWM_MOTOR_INST` | 10 kHz、边沿对齐。 |
| PWM C2 | TIMA0 CCP2 | PA15 | `PWM_MOTOR_INST` | 10 kHz、边沿对齐。 |
| PWM C3 | TIMA0 CCP3 | PB24 | `PWM_MOTOR_INST` | 10 kHz、边沿对齐。 |
| 左编码器 A | GPIOB | PB19 | `GPIO_ENCODER_LEFT_PHASE_AL_*` | 无上下拉、双边沿中断。 |
| 左编码器 B | GPIOB | PB18 | `GPIO_ENCODER_LEFT_PHASE_BL_*` | 无上下拉。 |
| 右编码器 A | GPIOA | PA24 | `GPIO_ENCODER_RIGHT_PHASE_AR_*` | 无上下拉、双边沿中断。 |
| 右编码器 B | GPIOA | PA17 | `GPIO_ENCODER_RIGHT_PHASE_BR_*` | 无上下拉。 |

当前配置不包含 TB6612FNG 方向/待机 GPIO，也不包含硬件 QEI。外接电机驱动器的方向、使能与 PWM 通道映射必须由实际接线图和应用代码明确规定，不能沿用旧的 TB6612FNG/QEI 引脚表。

## PWM 时钟与更新方式

`PWM_MOTOR_INST` 对应 TIMA0，使用 80 MHz 总线时钟，分频与预分频均为 1，周期计数为 8000：

```text
80,000,000 Hz / 8000 = 10,000 Hz
```

四个 CCP 通道共用同一周期，因此频率一致，比较值可独立更新。生成代码启用 CC0--CC3 输出，输出初始值为低电平，并将四个比较寄存器初始化为 8000。应用代码应使用生成的实例与通道索引，不要写死外设地址或通道号：

```c
PWM_MOTOR_INST
GPIO_PWM_MOTOR_C0_IDX
GPIO_PWM_MOTOR_C1_IDX
GPIO_PWM_MOTOR_C2_IDX
GPIO_PWM_MOTOR_C3_IDX
```

## 编码器中断与解码

PB19 配置为 GPIOB 双边沿中断，PA24 配置为 GPIOA 双边沿中断；两个中断组的优先级均为 1。PB18 与 PA17 是同组的另一相输入，但当前不是独立中断源。

若应用采用正交解码，应在中断中读取相应 A/B 两相的当前电平，以状态表计算增量；中断处理程序应保持短小，不执行串口输出、延时或阻塞操作。所有四个输入均未启用内部上下拉，外部编码器须提供可靠逻辑电平，并与 MCU 共地。

## 低功耗说明

当前生成代码为 TIMA0 与 SPI0 创建保存/恢复配置的接口。若后续进入会丢失外设寄存器的低功耗模式，应在应用中调用相应保存/恢复流程或重新初始化外设，并在实板验证 PWM、SPI 与编码器输入的恢复行为。
