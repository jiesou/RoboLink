# PlatformIO

## 样板

`ESPCanvas`（esp32dev，11 个对外设文件）。

- 外设文件只出 `xxx_init()` + `xxx_update()`，`main` 只串流程，不直接碰寄存器。

[TODO] ESPCanvas 不在本仓，本节按决策转述，未逐文件复核；首次照它落新工程时先读它现有外设文件的接口形状。

## 引脚

跟着工程已有的引脚文件走（小工程 `include/pins.h`），不要按原理图重排一遍针脚表。

## build & upload & monitor

- build：`pio run`
- upload：`pio run -t upload`
- monitor：`pio device monitor -p <口> -b <波特率>`

monitor 与 upload 都交工具链自己：`pio device monitor`、`pio run -t upload`。不自己开串口。认口用 `pio device list`，按产品串 / VID-PID 认，不按枚举号（号会变）。`pio device monitor` 的 `-p` 收设备名或序号，`-b` 定波特率。

## 崩溃

- **ESP32**：`Guru Meditation Error: Core 0 panic'ed` → dump 里的 PC/LR → `xtensa-esp32-elf-addr2line -e build/firmware.elf <地址>`
