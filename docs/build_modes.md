# 构建模式切换

唯一切换点为 [`Ball_Balance_Car/Config/build_config.h`](../Ball_Balance_Car/Config/build_config.h)：

```c
#define BOARD_IO_TEST_MODE (2)
```

- `1`：运行 `Tests/board_io_test.c`，测试 S1、S2、LED1、RGB LED2 与 UART0。
- `2`：运行 `Tests/st7735_test.c`。初始化 ST7735 屏幕，并每 2 秒依次显示红、绿、蓝整屏色块；不进入正式业务调度。
- `0`：运行 `Core/app_main.c`。后续正式的控制、视觉和硬件调度应从 `AppMain_init()` 与 `AppMain_run()` 接入。

默认构建为测试模式。也可不改文件，临时构建正式模式：

```powershell
cd ticlang
gmake clean
gmake EXTRA_CFLAGS=-DBOARD_IO_TEST_MODE=0 all
```

## 新增或扩展板级测试

板级测试的入口统一由 `BOARD_IO_TEST_MODE` 控制。新增测试前，先确认所需的
引脚、时钟、中断和外设均在 `Ball_Balance_Car/Ball_Balance_Car.syscfg` 中配置；不要手动修改
生成的 `ti_msp_dl_config.[ch]` 文件。

- 扩展现有冒烟测试时，优先在 `Tests/board_io_test.c` 中增加清晰、短小的测试逻辑。
- 需要独立模块时，在 `Tests/` 新建 `*_test.c` 和 `*_test.h`，提供
  `<Module>_init()` 与 `<Module>_run()` 接口，并在 `Core/main.c` 的测试分支调用。
- 同时在 `ticlang/makefile` 的 `OBJECTS`、编译规则中加入新的 `.c` 文件；否则源码
  不会进入固件。
- 更新 `Tests/test_source_layout.ps1` 中的必需文件或配置断言，并执行该脚本。

完成后执行 `gmake all`，记录验证层级（源码、构建或实板）以及串口输出、现象或
必要的硬件接线说明。正式业务代码应保持在 `Core/`，不要将其混入板级冒烟测试。
