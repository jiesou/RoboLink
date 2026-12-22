# STM32

## 代码结构

RoboLink 的应用代码在 `firmware/Core/Src/app_main/`，外设驱动在 `hal/`：一个外设一个 `.c/.h` 文件，只提供 `<外设>_init()`、`xxx_read/set(...)` 这类小接口（现有 `ws2812_init/set`、`ina226_init/read`）。`app_main.c` 只负责按顺序调用。`firmware/CMakeLists.txt` 通过 `APP_MAIN_Src` 递归收集应用源码，新文件放进 `hal/` 就会自动参与构建。

## 引脚

默认不另写 `pins.h`。CubeMX 会把 `.ioc` 里的 `GPIO_Label` 生成到 `Core/Inc/main.h` 的 `XXX_Pin` / `XXX_GPIO_Port` 宏，代码里用宏，不写裸引脚号。

[TODO] `firmware/RoboLink.ioc` 里 PA0 的 label 是 `X4_IN`，但生成的 `main.h` 里目前只有 `X0_IN` 到 `X3_IN` 的宏。使用 PA0 前先重新运行 CubeMX 生成并核对（网表显示 `X4_IN` 实际连接 U7 pin 10 = PA0）。CubeMX 生成代码与 CMake 配置需要分别执行。

## build、upload、monitor

命令见仓库根目录的 [VS Code 任务](../../../.vscode/tasks.json)。`build` 产物在 `firmware/build/Release/`；`upload` 通过 USB CDC 触发 DFU；烧录失败或设备反复重启时用 `flash-swd` 恢复。`upload` 和 `monitor` 都按 `usb-RoboLink_*` 识别串口。

没有 Arduino CLI 时，可以用 Linux 脚本 [`firmware/scripts/flash_usb.py`](../../../firmware/scripts/flash_usb.py) 触发 DFU 烧录。

agent 需要把日志写入文件再读取时：先在后台运行 `stty -F "$dev" 115200 raw -echo` 和 `cat "$dev" >> /tmp/ser.log`，再复位开发板；读完后清空文件，下次读到的就是新日志。SWD 复位命令：

```bash
openocd -f interface/cmsis-dap.cfg -f target/stm32f1x.cfg -c "init" -c "reset run" -c "exit"
```

`target/stm32f1x.cfg` 换成对应 MCU 的配置。使用板载 USB 口跑 CDC 时，SWD 复位和 CDC 枚举都需要等待，日志会在复位后出现。

## 崩溃

- **STM32 + CmBacktrace**：寄存器 dump → `addr2line -e build/projectname.elf -a -f <pc> <lr>`
- **裸 Cortex-M**：栈上有异常帧 `r0,r1,r2,r3,r12,lr,pc,xpsr`；读取 `0xE000ED28` 处的 SCB CFSR
