> 实测记录，来源是 DAPLink 直连读取 + 原理图网表导出，不是推演。

## 芯片实测

- `0xE0042000` 的 DEV_ID = `0x10006412`，`FLASHSIZE` 寄存器 = 32 KiB，写 `0x20002800` 起失败 → **32K Flash / 10K RAM**。
- `RCC_CFGR` = `0x0011040a`：HSE 12MHz、PLL×6、USB 预分频 ÷1.5，即 USB 时钟 48MHz 正确。
- 低密度器件头文件 `stm32f103x6.h` 相比 `xB` 少：TIM4、SPI2、USART3、I2C2、GPIOE。

## 影响 INA226

INA226 现在挂在 I2C2（PB10/PB11），C6T6 上该外设不存在。要在 C6T6 上测电流，I2C 得换到 I2C1；PB6/PB7 与 X0/X1 冲突，PB8/PB9 与 WS2812 冲突，需要重新分配引脚。

## D+ 上拉缺失

原理图网表里 `MCU_DP` 只有两个引脚：

| 器件 | 引脚 | 网络 |
| --- | --- | --- |
| U7 STM32F103 | PA12(33) | MCU_DP |
| U19 CH334R | DP4(2) | MCU_DP |

没有 1.5kΩ 上拉到 +3.3V。F103 的 USB 是外置 D+ 上拉，缺它主机看不到设备。

实测内部上拉（`GPIO_PULLUP`）：CH334R 下游口无任何枚举，`USB_ISTR` 一直 0。芯片内部上拉按 DS5319 表 35 的 RPU 是 30/40/50kΩ（typ 40k）；CH334R 手册只写“下行端口内置 USB Host 主机所需下拉电阻”，没给阻值。按 USB 2.0 规范主机侧 RPD 15kΩ 反推，40k 上拉只能留下约 0.9V，达不到检测门限——这个 0.9V 是推算，不是实测。

实测强行把 PA12 当推挽输出拉高（USB PHY 先置 `PDWN`），主机立刻在 CH334R 的 `1-7.2.1.4` 口记到 `new full-speed USB device`，随后因设备不应答而报 `error -32`。说明 D+/D- 走线、Hub 下游口都是通的，缺的只是这颗上拉。F103 的 `USB_CNTR` 没有控制上拉位的寄存器，`HAL_PCDEx_SetConnectionState` 也只是空壳，软件补不了。

补一颗 1.5kΩ（PA12 → +3.3V）即可。同网络也没有 ESD 器件（HOST_DP 侧有 SRV05-4，MCU_DP/MCU_DM 没有）。
