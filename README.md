# 药品配送小车固件

基于 TI MSPM0G3507 的药品配送小车固件工程。项目采用 CCS 与 TI Arm Clang，
以 `DrugDeliveryCar/DrugDeliveryCar.syscfg` 作为引脚、时钟和外设配置的唯一来源。

当前工程处于**板级 I/O 测试模式**：默认测试按键、LED 和 UART；正式的小车业务
调度接口已预留，但尚未实现电机和编码器的应用控制逻辑。

## 项目结构

```text
Car/
├── DrugDeliveryCar/                  CCS 工程根目录
│   ├── Core/                         程序入口与正式应用接口
│   ├── Config/build_config.h         构建模式开关
│   ├── Tests/                        板级 I/O 测试代码
│   ├── DrugDeliveryCar.syscfg        SysConfig 配置源
│   └── targetConfigs/MSPM0G3507.ccxml  XDS110 调试目标配置
├── docs/                             引脚、时钟与资源说明
└── README.md
```

`Debug/`、`Release/` 和 clangd 缓存是本机生成的构建产物，不纳入版本控制。

## 本地 AI 指引

如成员需要使用 AI 助手，可在仓库根目录自行创建 `AGENTS.md`，记录本机 CCS、SDK、
工具链或个人工作流要求。该文件属于本地配置，已被 Git 忽略，不应提交到仓库。

## 已配置的硬件资源

- MCU：MSPM0G3507（LQFP-64）
- 调试配置：XDS110，见 `DrugDeliveryCar/targetConfigs/MSPM0G3507.ccxml`
- UART0：PA10 TX，115200 baud，仅发送
- 板载 I/O：S1、S2、LED1 和 RGB LED2
- PWM：TIMA0 的四路 10 kHz 输出（PA8、PA22、PA15、PB24）
- 编码器：四路 GPIO 输入；PB19、PA24 为双边沿中断源
- 屏幕：SPI0（PA11 SCLK、PB17 PICO）及 PB1/PB20/PB13 控制 GPIO

详细的引脚和电机/编码器资源分配见 [引脚说明](docs/pinout.md) 与
[PWM 与编码器 GPIO 资源说明](docs/motor_pwm_qei_resources.md)。

## 构建与下载

1. 在 CCS 中导入或打开 `DrugDeliveryCar/` 工程。
2. 确认已安装与工程兼容的 MSPM0 SDK、SysConfig 和 TI Arm Clang 工具链。
3. 选择 `Debug` 配置并使用 CCS 的 **Build Project** 构建。构建会根据
   `DrugDeliveryCar.syscfg` 生成所需的配置文件。
4. 连接与 `MSPM0G3507.ccxml` 相匹配的 XDS110 后，在 CCS 中下载并调试。

不要手动编辑 `Debug/` 中的 `ti_msp_dl_config.c/.h` 等生成文件；需要变更外设、
时钟或引脚时，修改 `DrugDeliveryCar/DrugDeliveryCar.syscfg` 并重新生成。

## 运行模式

模式开关位于 `DrugDeliveryCar/Config/build_config.h`：

```c
#define BOARD_IO_TEST_MODE (2)
```

- `1`：运行 `Tests/board_io_test.c`，测试板载按键、LED 和 UART。
- `2`（默认）：运行 `Tests/st7735_test.c`。启动后初始化 ST7735（128×160）屏幕，
  依次全屏显示红、绿、蓝，每种颜色保持约 2 秒。
- `0`：运行 `Core/app_main.c` 中的 `AppMain_init()` 与 `AppMain_run()`。该入口目前
  仅完成 SysConfig 初始化，为正式业务逻辑预留位置。
