# STM32

## 样板

RoboLink 本仓：`Core/Src/app_main/` 加 `app_main/hal/`。

- 外设一个文件一个：`hal/<外设>.c/.h`，只出 `<外设>_init()`、`xxx_read/set(...)` 这类小接口（本仓现有 `ws2812_init/set`、`ina226_init/read`）。
- `app_main.c` 只串流程：初始化、读数、打印、认命令，不塞外设细节。
- CMake 已把 `Core/Src/app_main/*.c` 收进去（`CMakeLists.txt` 的 `APP_MAIN_Src` glob），新外设文件放进 `hal/` 就自动进构建。

## 引脚

不另写 `pins.h`。CubeMX 把 `.ioc` 的 `GPIO_Label` 生成为 `Core/Inc/main.h` 里的 `XXX_Pin` / `XXX_GPIO_Port` 宏对，用宏，别写裸引脚号：

```c
HAL_GPIO_WritePin(CH0_EN_GPIO_Port, CH0_EN_Pin, GPIO_PIN_SET);
```

[TODO] 已知一处影子漂移：`RoboLink.ioc` 里 PA0 的 label 是 `X4_IN`，但生成的 `main.h` 里没有 `X4_IN_Pin` 宏（`X0_IN`~`X3_IN` 都有）。用 PA0 前先手工重跑 CubeMX 生成核对，不要按 `.ioc` 猜宏名。「生成代码」不做成任务，与 CMake 的 generate 分开。

## build & upload & monitor

命令以本仓 `.vscode/tasks.json` 为例，照工程自己的实际工具链定死：

- `build`：`cube cmake --build --preset Release`（preset 见 `CMakePresets.json` 的 Debug/Release）。configure 的 toolchain 走 `cube-cmake`，见 `.vscode/settings.json`。
- `upload`（本仓默认路）：USB CDC 触发 DFU 后 `arduino-cli upload -p <口> -b STMicroelectronics:stm32:GenF1:upload_method=dfu2Method --input-file build/Release/RoboLink.bin`。口按 by-id 产品串找（`usb-RoboLink_*`），不写死 `ttyACM*`。
- SWD 恢复（DFU/bootloader 不可用、boot loop 时）：OpenOCD，label 名 `flash-swd`。`scripts/upload.py` 只跑 `upload` label，这条直接跑命令。
- `monitor`（本仓）：`tio <by-id 口> -b 115200`，没有现成的工具链 monitor 命令就用 tio 定死在 label 里。
- 退路：没装 arduino-cli 时，工程根的 `scripts/flash_usb.py`（termios + by-id）触发 DFU 烧录，Linux 专用，拷到别的工程前先看它认的是哪把口、翻哪根 DTR。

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
