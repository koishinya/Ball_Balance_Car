# 车载平衡滚球运动控制系统

本仓库用于完成 [`docs/H题_车载平衡滚球运动控制系统.pdf`](docs/H题_车载平衡滚球运动控制系统.pdf) 所述的车载平衡滚球运动控制系统。工程基于 TI MSPM0G3507、CCS 与 TI Arm Clang；项目以已有的车载基础驱动为基线，逐步实现屏幕显示、电机控制、编码器采样和控制算法。

`Ball_Balance_Car/Ball_Balance_Car.syscfg` 是引脚、时钟和外设配置的唯一来源。不要手动修改 SysConfig 生成的 `ti_msp_dl_config.c/.h` 文件。

## 项目结构

```text
BallBalanceCar/
├── Ball_Balance_Car/                 CCS 工程根目录
│   ├── Core/                         程序入口与应用接口
│   ├── Config/build_config.h         当前分支的测试模式开关
│   ├── Motor/                        电机、PID 与通信模块（feature/motor）
│   ├── Screen/                       ST7735 屏幕驱动（screen 分支）
│   ├── Tests/                        独立测试代码
│   ├── Ball_Balance_Car.syscfg       SysConfig 配置源
│   └── targetConfigs/MSPM0G3507.ccxml
├── docs/                             题目、硬件资源与接口说明
└── README.md
```

## 分支与测试模式规则

测试模式由本分支的 `Ball_Balance_Car/Config/build_config.h` 中的 `BOARD_IO_TEST_MODE` 选择。模式号按两位范围划分，避免不同分支的测试入口混用。

| 分支 | 模式号 | 对应入口 | 说明 |
| --- | --- | --- | --- |
| `main` | `00` | `AppMain_init()` / `AppMain_run()` | 正式应用入口 |
| `main` | `01` | `BoardIoTest_init()` / `BoardIoTest_run()` | 按键、LED、UART 的板级 I/O 测试 |
| `feature/screen` | `10` | `St7735Test_init()` / `St7735Test_run()` | ST7735 全屏颜色循环测试 |
| `feature/screen` | `11` | `PicTest_init()` / `PicTest_run()` | ST7735 图片显示测试 |
| `feature/motor` | 原有配置 | `BoardIoTest_*` 或 `AppMain_*` | 尚无独立的电机测试入口，因此不分配 `20/21` 模式 |

当前 `feature/screen` 分支默认使用模式 `10`。屏幕 DMA 压力测试已移除，不再保留对应模式或测试文件。

## 已配置的基础硬件资源

- MCU：MSPM0G3507（LQFP-64）
- 调试：XDS110，配置见 `Ball_Balance_Car/targetConfigs/MSPM0G3507.ccxml`
- UART0：PA10 TX，115200 baud
- 板载 I/O：S1、S2、LED1、RGB LED2
- 电机 PWM：TIMA0 四路 10 kHz 输出（PA8、PA22、PA15、PB24）
- 编码器：四路 GPIO 输入，其中 PB19、PA24 使用双边沿中断
- 屏幕：SPI0（PA11 SCLK、PB17 PICO）与 PB1/PB20/PB13 控制 GPIO

具体分配请查阅 [引脚说明](docs/pinout.md)、[电机与编码器资源说明](docs/motor_pwm_qei_resources.md) 和 [屏幕接口说明](docs/screen_api_guide.md)。

## 构建

1. 在 CCS 中导入 `Ball_Balance_Car/` 工程。
2. 安装与工程匹配的 MSPM0 SDK、SysConfig 与 TI Arm Clang 工具链。
3. 选择 `Debug` 配置并使用 CCS 的 **Build Project** 构建；SysConfig 会根据 `Ball_Balance_Car.syscfg` 生成配置文件。
4. 使用与 `MSPM0G3507.ccxml` 匹配的 XDS110 下载和调试。

`Debug/`、`Release/` 和 clangd 缓存为本地生成物，不应提交。
