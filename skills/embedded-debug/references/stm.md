# STM32

## 样板

RoboLink 本仓的应用位于 [`firmware/Core/Src/app_main/`](../../../firmware/Core/Src/app_main/)，外设驱动在 `hal/`。

- 外设一个文件一个：`hal/<外设>.c/.h`，只出 `<外设>_init()`、`xxx_read/set(...)` 这类小接口（本仓现有 `ws2812_init/set`、`ina226_init/read`）。
- `app_main.c` 只串流程：初始化、读数、打印、认命令，不塞外设细节。
- `firmware/CMakeLists.txt` 用 `APP_MAIN_Src` 递归收集应用源码，新外设文件放进 `hal/` 就自动进构建。

## 引脚

默认不另写 `pins.h`。CubeMX 把 `.ioc` 的 `GPIO_Label` 生成为 `Core/Inc/main.h` 里的 `XXX_Pin` / `XXX_GPIO_Port` 宏对，用宏，别写裸引脚号：

```c
HAL_GPIO_WritePin(CH0_EN_GPIO_Port, CH0_EN_Pin, GPIO_PIN_SET);
```

[TODO] `firmware/RoboLink.ioc` 里 PA0 的 label 是 `X4_IN`，生成的 `main.h` 里目前只有 `X0_IN` 到 `X3_IN` 的宏。用 PA0 前先手工重跑 CubeMX 生成并核对。CubeMX 生成代码与 CMake 配置独立执行。

## build & upload & monitor

RoboLink 的命令见仓库根目录的 [VS Code 任务](../../../.vscode/tasks.json)。`build` 的产物在 `firmware/build/Release/`，`upload` 通过 USB CDC 触发 DFU，烧录失败或设备反复重启时用 `flash-swd` 恢复。`upload` 和 `monitor` 都按 `usb-RoboLink_*` 识别串口。

没有 Arduino CLI 时，用 Linux 脚本 [`firmware/scripts/flash_usb.py`](../../../firmware/scripts/flash_usb.py) 触发 DFU 烧录。

看启动输出（已有稿的退路，agent 落文件读时用）：**设备复位前，串口通常一片空白。** 人看用 `monitor` label；agent 要把日志落文件再读时，后台 `cat` 写文件，再复位：

```bash
dev=$(ls /dev/serial/by-id/usb-RoboLink_* | head -1)
while :; do stty -F "$dev" 115200 raw -echo 2>/dev/null && cat "$dev" | while read -r line; do printf '[%s] %s\n' "$(date +%H:%M:%S)" "$line"; done; sleep 1; done >> /tmp/ser.log 2>&1 &
openocd -f interface/cmsis-dap.cfg -f target/stm32f1x.cfg -c "init" -c "reset run" -c "exit"
tail -50 /tmp/ser.log; : > /tmp/ser.log   # 读完清空，下次读到的全是新内容
printf 'AT\r\n' > "$dev"                  # 发命令
fuser -k "$dev" 2>/dev/null               # 停止
```

`target/stm32f4x.cfg` 这类换成自己 MCU 的配置；本仓是 `stm32f1x`。板载 USB 口跑 CDC 时，SWD 复位与 CDC 枚举都要等，日志在复位后才来。

## 崩溃

- **STM32 + CmBacktrace**：寄存器 dump → `addr2line -e build/projectname.elf -a -f <pc> <lr>`
- **裸 Cortex-M**：栈上有异常帧 `r0,r1,r2,r3,r12,lr,pc,xpsr`；读 `0xE000ED28` 处的 SCB CFSR
