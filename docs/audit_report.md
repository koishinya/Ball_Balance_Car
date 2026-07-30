# 🔍 Ball_Balance_Car 工程审计报告

**审计时间**: 2026-07-30  
**审计目标**: 确认从 `balancecar` 移植后的工程完整性、SysConfig 正确性、遗留代码清理情况

---

## 一、已完成的正确改动 ✅

| 文件 | 改动内容 | 状态 |
|------|---------|:----:|
| `Ball_Balance_Car/Tracker/line_sensor.h` | 引脚更新为 `SDA→PA16, SCL→PA29 (I2C1)`，增加 LQFP-64 兼容说明 | ✅ |
| `Ball_Balance_Car/Comm/uart_comm.h` | **已删除** K230 相关声明 (`UART_SendByte_K230`, `UART_ReceiveByte_K230`, `UART_SendString_K230`, `UART_FlushRx_K230`) | ✅ |
| `Ball_Balance_Car/Comm/uart_comm.c` | **已删除** K230 收发实现和 UART1 中断处理 | ✅ |
| `Ball_Balance_Car/Ball_Balance_Car.syscfg` | 添加 I2C1 外设 (`I2C_LINE_SENSOR`)，SDA=PA16 | ✅ |

---

## 二、严重问题 🔴 — 必须修复

### 问题 1：TIMG0 周期未改为 20ms

**位置**: `Ball_Balance_Car.syscfg` → TIMER_0

```
当前值: timerPeriod = "100 ms"
期望值: timerPeriod = "20 ms"
```

**影响分析**:

| 项目 | 100ms (当前) | 20ms (期望) | 后果 |
|------|:-----------:|:----------:|------|
| 循迹控制频率 | 10 Hz | 50 Hz | 小车 S 型剧烈摆动 |
| `g_sys_tick_ms` 累加 | 实际100ms才+20 | 实际20ms+20 | 计时跑快5倍 |
| A点刹车时机 | 提前 5 倍触发 | 正常 | 可能半路就停 |
| 里程计更新 | 500ms一次 | 100ms一次 | 里程滞后 |

**解决方案**: 在 SysConfig GUI 中打开 TIMER_0，将 Timer Period 从 `100 ms` 改为 `20 ms`，其余参数（timerClkDiv=4, timerClkPrescale=100, interrupts=ZERO）保持不变。

---

### 问题 2：I2C1 配置可能不完整

**位置**: `Ball_Balance_Car.syscfg` → I2C1 (`I2C_LINE_SENSOR`)

**当前 syscfg 片段**:
```js
I2C1.$name                             = "I2C_LINE_SENSOR";
I2C1.basicEnableController             = true;
I2C1.peripheral.$assign                = "I2C1";
I2C1.peripheral.sdaPin.$assign         = "PA16";
// 缺少: sclPin.$assign
// 缺少: i2cMode
// 缺少: targetBitRate
```

**请检查以下三项**:

| 参数 | 期望值 | SysConfig 位置 |
|------|--------|--------------|
| SCL 引脚 | **PA29** | peripheral → sclPin |
| 模式 | **Controller** | i2cMode |
| 速率 | **100000** (100kbps) | targetBitRate |

**同时注意接线**:

```
YB-MUX04          MSPM0G3507
  SDA     →       PA16 (I2C1_SDA)
  SCL     →       PA29 (I2C1_SCL)
  VCC     →       3.3V
  GND     →       GND
```

---

## 三、建议清理 🟡 — 推荐修复

### 问题 3：app_main.c 遗留送药代码

**文件**: `Ball_Balance_Car/Core/app_main.c`

**(a) 未使用的全局变量 — 第45行**

```c
volatile task_state_t g_task_state = TASK_IDLE;
```

`g_task_state` 只在 `#if !LINE_FOLLOWING_MODE` 分支中使用。当前 `LINE_FOLLOWING_MODE=1`，等效于死代码。建议删除或将此行也包在 `#if !LINE_FOLLOWING_MODE` 中。

**(b) 已经不存在的 K230 中断使能 — 第667行**

```c
NVIC_EnableIRQ(UART_K230_INST_INT_IRQN);     /* UART1: K230指令 */
```

`UART_K230` 相关代码已从 `uart_comm.c/h` 中删除，但这行还在。编译会报 `UART_K230_INST_INT_IRQN` 未定义的错误。建议直接删除此行。

---

### 问题 4：line_sensor.c 注释与配置不符

**文件**: `Ball_Balance_Car/Tracker/line_sensor.c` — 第 5 行

```c
// 当前: "通过I2C0读取YB-MUX04模块..."
// 实际: 已改用 I2C1 (PA16/PA29)
```

建议改为：`"通过I2C1读取YB-MUX04模块 (PA16=SDA, PA29=SCL)"`

---

## 四、无需改动的正确文件 ✅

| 文件 | 说明 |
|------|------|
| `Ball_Balance_Car/Core/main.c` | 正确，`BOARD_IO_TEST_MODE` 机制不变 |
| `Ball_Balance_Car/Motor/motor.c` | 完全复用 |
| `Ball_Balance_Car/Motor/motor.h` | 完全复用 |
| `Ball_Balance_Car/Motor/pid.c` | 完全复用 |
| `Ball_Balance_Car/Motor/pid.h` | 完全复用 |
| `Ball_Balance_Car/Tests/board_io_test.c` | 保留 |
| `Ball_Balance_Car/Config/build_config.h` | 已添加 `LINE_FOLLOWING_MODE` |

---

## 五、修复操作清单

```
□ 1. SysConfig → TIMER_0 → Timer Period: 100ms → 20ms
□ 2. SysConfig → I2C1 → SCL pin: PA29
□ 3. SysConfig → I2C1 → Mode: Controller, Rate: 100000
□ 4. app_main.c → 第45行: 删除或包裹 volatile task_state_t
□ 5. app_main.c → 第667行: 删除 NVIC_EnableIRQ(UART_K230...)
□ 6. line_sensor.c → 第5行注释: I2C0 → I2C1
□ 7. Build Project → 确认 0 error
```

修复顺序建议：**SysConfig 先改（1→2→3），再改代码（4→5→6），最后 Build**。
