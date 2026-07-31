# 车载平衡滚球运动控制系统

本仓库用于完成 [`docs/H题_车载平衡滚球运动控制系统.pdf`](docs/H题_车载平衡滚球运动控制系统.pdf) 所述的车载平衡滚球运动控制系统。工程基于 TI MSPM0G3507、CCS 与 TI Arm Clang。

`Ball_Balance_Car/Ball_Balance_Car.syscfg` 是引脚、时钟和外设配置的唯一来源。请勿手动修改 SysConfig 生成的 `ti_msp_dl_config.c/.h` 文件。

## 项目结构

```text
BallBalanceCar/
├── Ball_Balance_Car/                 CCS 工程根目录
│   ├── Core/                         程序入口与应用接口
│   ├── Config/build_config.h         当前分支的测试模式开关
│   ├── Motor/                        电机、PID 与通信模块（feature/motor）
│   ├── Screen/                       ST7735 屏幕驱动（feature/screen）
│   ├── Tests/                        独立测试代码
│   ├── Ball_Balance_Car.syscfg       SysConfig 配置源
│   └── targetConfigs/MSPM0G3507.ccxml
├── docs/                             题目、硬件资源与接口说明
└── README.md
```

不同分支只包含各自正在开发的功能模块；合并前请以分支内容和 `Config/build_config.h` 为准。

## 基础硬件资源

- MCU：MSPM0G3507（LQFP-64）
- 调试：XDS110，配置见 `Ball_Balance_Car/targetConfigs/MSPM0G3507.ccxml`
- UART0：PA10 TX，115200 baud
- 板载 I/O：S1、S2、LED1、RGB LED2
- 电机 PWM：TIMA0 四路输出（PA8、PA22、PA15、PB24）
- 编码器：PB19、PB18、PA24、PA17
- 屏幕：SPI0（PA11 SCLK、PB17 PICO）及 PB1/PB20/PB13 控制 GPIO

具体分配见 [引脚说明](docs/pinout.md)、[电机与编码器资源说明](docs/motor_pwm_qei_resources.md)；屏幕接口以 `feature/screen` 分支的说明为准。

## 构建与下载

1. 在 CCS 中导入 `Ball_Balance_Car/` 工程。
2. 安装与工程匹配的 MSPM0 SDK、SysConfig 和 TI Arm Clang 工具链。
3. 选择 `Debug` 配置后使用 CCS 的 **Build Project** 构建。
4. 使用与 `MSPM0G3507.ccxml` 匹配的 XDS110 下载和调试。

`Debug/`、`Release/` 和 clangd 缓存是本地生成物，不应提交。
