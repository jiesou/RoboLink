# USB 烧录与 CDC

## 路线

应用固件平时跑 USB CDC。要烧录时，主机通过同一个 CDC 连接触发复位，应用跳进 flash 里的 DFU bootloader，由 dfu-util 写入。只连一根 USB 线。

- Bootloader：`rogerclarkmelbourne/STM32duino-bootloader`，8 KB 占 `0x08000000`，应用区 `0x08002000`，DFU 设备 `0x1EAF:0x0003`，上传用 alt setting 2。
- 首次烧 bootloader 用 SWD 或 ROM 串口（BOOT0 拉高 + PA9/PA10），一次性。

## 触发

照抄官方 core 的两处逻辑：

- `USBDevice/src/cdc/usbd_cdc_if.c`：`SET_CONTROL_LINE_STATE` 里 `dtr_toggling++`，`USBD_CDC_Receive` 里 `dtr_toggling > 3` 才调 hook。
- `SrcWrapper/src/stm32/bootloader.c`：`dtr_togglingHook` 匹配 4 字节 `1EAF` 后 `NVIC_SystemReset()`。

主机侧按 `Arduino_Tools` 的 `upload_reset` 时序：DTR 翻 4 次，间隔 50ms，再写 `1EAF`。

## 放宽触发

（待定）DTR 翻满 4 次直接复位，不等 `1EAF`。这个信号本身足够明显，且 Agent 用 pyserial 只翻 DTR 就能让板子复位进烧录，不必构造数据包。

## 链接地址

应用固件从 `0x08002000` 起：`firmware/STM32F103xx_FLASH.ld` 的 `FLASH ORIGIN`、启动文件向量表地址、`SystemInit()` 里的 `SCB->VTOR` 一起改。

## 工具

- Arduino IDE：Board `Generic STM32F1` → Blue Pill F103C8，USB support 选 `CDC (generic 'Serial' supersede U(S)ART)`，Upload method 选 `Maple DFU Bootloader 2.0`。
- PlatformIO：`upload_protocol = dfu`，`build_flags` 保留 `-DBL_LEGACY_LEAF`。
- 手工翻转4次DTR
- Windows 一次性把 `1EAF:0003` 绑到 WinUSB/libusb。
