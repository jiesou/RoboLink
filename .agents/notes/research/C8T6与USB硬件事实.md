> 实测记录，来源是 DAPLink 直连读取 + USB 实际枚举，不是推演。

## 芯片

- `0xE0042000` 的 DEV_ID = `0x20036410`，`FLASHSIZE` = 64 KiB → **C8T6，64K Flash / 20K RAM**。
- `RCC_CFGR` = `0x0011040a`：HSE 12MHz、PLL×6、USB 预分频 ÷1.5，USB 时钟 48MHz。
- I2C2 存在，INA226 挂在 PB10/PB11 不用改。

## D+ 上拉

板子上 D+ 到 +3.3V 的 1.5k 上拉是硬连的。设备复位后 D+ 仍为高，CH334R 与主机看不到断开，不会重新枚举；固件必须在 USB 初始化前把 PA12 拉低几毫秒制造一次断开，再放开。

`USB_DEVICE/App/usb_device.c` 的 `MX_USB_DEVICE_Init` 里已这么做，STM32duino bootloader 也自带同样的处理。

## USB

CH334R 第 4 路下行口内接主控，主机侧看到 `0483:5740`（应用 CDC）与 `1eaf:0003`（DFU bootloader），同一根线可通信也可烧录。