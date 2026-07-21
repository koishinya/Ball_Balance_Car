# 药品配送小车

本仓库是基于 MSPM0G3507 的药品配送小车固件基础工程。仓库提交应用源码、
SysConfig 配置、目标板配置、文档和可重复执行的检查；固件、对象文件和 IDE
构建输出均不纳入版本控制。

## 目录说明

- `Core/`：程序入口与正式应用调度接口。
- `Config/`：编译期模式配置。
- `Tests/`：板级冒烟测试和仓库结构检查。
- `drug_delivery_car.syscfg`：引脚、时钟和外设的 SysConfig 配置源。
- `targetConfigs/`：XDS110 调试目标配置。
- `ticlang/`：TI Arm Clang 的 Makefile 工程。
- `docs/`：引脚、构建模式和测试扩展说明。

TB6612FNG 双路 PWM、MG310 硬件/软件正交编码器及其复用和电气约束，参阅
[电机 PWM 与正交编码器资源说明](docs/motor_pwm_qei_resources.md)。

## 构建模式与新增测试

构建模式的切换方式、测试模式的用途，以及新增或扩展板级测试的规范，统一参阅
[构建模式与测试扩展说明](docs/build_modes.md)。修改 `Config/build_config.h` 或
向 `Tests/` 增加测试前，请先按该文档执行。

## 构建

安装 MSPM0 SDK、SysConfig CLI 与 TI Arm Clang 后，按本机环境调整
`ticlang/makefile` 顶部的 `MSPM0_SDK_INSTALL_DIR`、`SYSCONFIG_TOOL` 和
`TICLANG_ARMCOMPILER` 路径。

```powershell
cd ticlang
gmake all
```

## 基础检查

无需工具链或开发板即可运行仓库级检查：

```powershell
powershell -ExecutionPolicy Bypass -File Tests/test_source_layout.ps1
```

如本机已安装 MSPM0 SysConfig 检查工具，可在仓库根目录额外运行
`check_syscfg.py .`。该项为可选静态检查，不能替代实际构建或硬件验证。
硬件行为仍须构建、烧录后在目标板上确认。
