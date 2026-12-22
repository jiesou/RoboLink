# PlatformIO

## 代码结构

参考 `ESPCanvas`（esp32dev，11 个外设文件）：每个外设一个文件，只提供 `xxx_init()` 和 `xxx_update()`；`main` 只负责按顺序调用，不直接操作寄存器。

## 引脚

沿用工程已有的引脚文件（小工程是 `include/pins.h`），不要按原理图重新排针脚表；和网表不一致时以网表为准（读法见 SKILL.md 的「读网表」）。

## build、upload、monitor

- build：`pio run`
- upload：`pio run -t upload`
- monitor：`pio device monitor -p <口> -b <波特率>`

用 `pio device list` 识别串口，按产品字符串 / VID-PID 匹配，不要用枚举号（会变化）。`-p` 接受设备名或序号，`-b` 指定波特率。

## 崩溃

- **ESP32**：出现 `Guru Meditation Error: Core 0 panic'ed` 时，从 dump 中取 PC/LR → `xtensa-esp32-elf-addr2line -e build/firmware.elf <地址>`
