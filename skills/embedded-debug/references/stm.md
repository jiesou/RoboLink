# STM32

## 代码结构

应用业务代码： `firmware/Core/Src/app_main/`
    - `app_main.c` 只负责按顺序调用。保持单薄。
    - 一个应用业务逻辑一个 `.c/.h`  文件，最多提供 `<应用业务>_init()`、`xxx_update()` 两个接口。根据合理需求，可以暴露字段。

外设驱动： `firmware/Core/Src/app_main/hal/`：
    - 一个外设一个 `.c/.h` 文件，只提供 `<外设>_init()`、`xxx_update/read/set(...)` 这类小接口。根据合理需求，可以暴露字段。
    - 接口内判断 Tick 到时机则动作，别阻塞。

`firmware/CMakeLists.txt` 通过 `APP_MAIN_Src` 递归收集应用源码，新文件放进 `app_main/**/*` 就会自动参与构建。

## 工程 CubeMX 配置模板检查单

0. 始终用 `cube` CLI 来配整个 CMake 工程，不要自己从头写。
1. 在 `System Core → SYS → Debug` 显式选 `Serial Wire`。核对网表和 `.ioc`，SWD 几乎总是要选好的。
2. 查 MCU 的高速时钟引脚和实板装配来配置好晶振管脚：原理图标 8 MHz，板上可能焊了 12 MHz。想办法确认，有疑问时可用 MCO 引出 HSE 实测。频率未确认允许用 HSI 验证启动，但不把 HSI 当作可交付方案：始终警告用户，接了外部晶振，但实际没用上。
3. 在 `Clock Configuration` 填入实际输入频率，按芯片限制配置时钟源、PLL 和分频，核对 SYSCLK、总线及所用外设时钟（如 USB 48 MHz）。生成后对照 `.ioc` 检查 `SystemClock_Config()` 和使用 HSE 时生效的 `HSE_VALUE`。
4. 首烧，需确认 SWD 能重新连接、程序一切正常。

## 引脚

STM32 环境下，默认不另写 `pins.h`。CubeMX 会把 `.ioc` 里的 `GPIO_Label` 生成到 `Core/Inc/main.h` 的 `XXX_Pin` / `XXX_GPIO_Port` 宏，代码里用宏，不写裸引脚号。


## 崩溃

- **STM32 + CmBacktrace**：寄存器 dump → `addr2line -e build/projectname.elf -a -f <pc> <lr>`
- **裸 Cortex-M**：栈上有异常帧 `r0,r1,r2,r3,r12,lr,pc,xpsr`；读取 `0xE000ED28` 处的 SCB CFSR
