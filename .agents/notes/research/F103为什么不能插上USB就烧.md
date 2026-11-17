# F103 为什么不能插上 USB 就烧

> 草稿。只讨论 MCU 自己的 USB 外设，外挂桥接芯片那条线不在本文范围内。

## F103 的 ROM 里没有 USB DFU

这是整件事的大前提，先说清楚。

ST 在每颗 STM32 的 ROM 里烧了一段 bootloader，出厂就在，不占 flash。这个 bootloader 提供哪种接口来烧录，是**系列决定的**：

- F103：只有 USART1，PA9/PA10，拉高 BOOT0 复位进入。
- F0 / F2 / F3 / F4 / F7 / G0 / G4 / L0 / L1 / L4 / L5 / H5 / H7 / U5 等等：都带 USB DFU。

AN2606 的表里，`DFU (USB device)` 这一行在 F105/F107 上有，在 F103 上没有。DS5319 的数据手册写得更直白：bootloader "is used to reprogram the flash memory **by using USART1**"。

还有一个佐证：F103 的 ROM bootloader 跑在内部 HSI 24 MHz 上，AN2606 明确写 "No external quartz is required"。24 MHz 产生不了 48 MHz 的 USB 时钟，**它物理上就不具备 USB 能力。**

所以 F103 的天生状态是：**想烧程序，必须拉 BOOT0 接 USB-TTL，或者接 SWD 下载器。插一根 USB 线直接烧，做不到。**

网上那些「Blue Pill 免下载器 USB DFU」的教程，实际操作的都是**已经被别人预刷进 flash 的 bootloader**，不是 ROM 里的。

后面的所有讨论，前提都是「先把 bootloader 刷进 flash」。

## CubeMX 里那个 DFU 勾

CubeMX 的 USB 外设配置里有一个 `Download Firmware Update Class (DFU)`。勾上它，生成工程，会得到一坨现成的 DFU 代码。

**但它不是一个能用的产品。** 它只是「一段实现 DFU 协议的代码」，不是「一个能烧录的芯片」。原因很简单：

勾出来的工程声明了 `USBD_DFU_APP_DEFAULT_ADD = 0x08008000`——它默认把 flash 的前 32 KB 让出去。也就是说，**这个工程本身就假设前面还有东西。** 它假设自己不会被放在 `0x08000000`。

所以真正的结构是两个工程：

1. **bootloader 工程**：放在 `0x08000000`，占前 32 KB（或者自己改小），开机后枚举成 DFU 设备，等待被写。
2. **用户工程**：从 `0x08008000`（或你定的偏移）起，正常的业务代码。

用户工程启动时要改三处：链接脚本的 `FLASH ORIGIN`、启动文件的向量表地址、`SystemInit()` 里的 `SCB->VTOR`。漏掉 `VTOR` 是最常见的坑——程序跑得起来，一进中断就飞。

**而这两者之间的切换，是你要自己设计的。** 芯片上电时从 `0x08000000` 起跑 bootloader，bootloader 判断完再跳到用户工程。判断条件是什么？官方代码留的是空白，常见选法是留一个按键——按住按键上电就进烧录模式，不按就进用户代码。

这套东西能工作，但很难说是「用户体验」。

## 为什么别家不用这么麻烦

因为在 F4、G4 这些芯片上，那个勾**开箱即用**。

它们的 ROM 自带 USB DFU，flash 前面对应也不用留。要烧程序，拔掉 USB 线、按住 BOOT0、插回去——PC 上直接出现一个 DFU 设备，烧就是了。

F103 不行，原因就是开头说的那条：ROM 里只有串口。

所以「勾 DFU 不能用」这个印象，是 F103 特有的。同一套 ST 工具链在更新的芯片上是好用的，只是老芯片在硬件层面就不支持。

## 社区怎么把它做成傻瓜式

既然官方这条路在 F103 上这么别扭，社区自己填了坑。

### 早期 Arduino 与 Maple

2010 年 LeafLabs 做 Maple 的时候，STM32 的 Arduino 生态还不存在。他们的目标很明确：**一块板子，一根 USB 线，点一下上传就能跑。**

为此他们必须先解决一个硬件问题：STM32F103 只有一个 USB 口，而串口和烧录要用同一个口。所以他们做了一个 8 KB 的 bootloader 放在 `0x08000000`，用户程序从 `0x08002000` 起。

平时用户程序枚举成串口。要烧的时候，主机的上传工具先发一组信号让板子复位，bootloader 接管，枚举成 DFU 设备，`dfu-util` 把新固件写进去，写完复位回用户程序。

这就是 **Maple DFU bootloader**，设备 ID 是 `0x1EAF:0x0003`。

那组「让板子复位的信号」是怎么定的？Maple 当年的做法是：翻转 DTR/RTS，然后往串口写 4 个 ASCII 字符 `1EAF`。`1EAF` 是 `LeafLabs` 的变体。

这个约定后来在 STM32 的 Arduino 生态里活了下来。

### 后来的 STM32duino-bootloader

LeafLabs 之后项目停摆，Roger Clark 接手，做了 `STM32duino-bootloader`——同一套思路的重写版，8 KB，支持更多板子，触发约定保持兼容（还是 `1EAF`）。

### ST 官方出 Arduino 内核的时候

ST 后来自己出了一个 Arduino 内核（`Arduino_Core_STM32`），这是现在主流的那个。

**按道理 ST 应该不会保留社区的触发约定。** 但这里有个现实问题：这个内核要服务几十种 STM32 板子，而 F103 这类老芯片的 ROM 里没有 USB DFU，用户又占大头。如果不支持社区的 bootloader，那些用户就没法用。

所以 ST 的官方内核里保留了这个特性，而且是**一等的支持**：

`boards.txt` 里 F1 系列的板子写死：

```
GenF1.upload.vid.0=0x1eaf
GenF1.upload.pid.0=0x0003
GenF1.menu.upload_method.dfu2Method=Maple DFU Bootloader 2.0
GenF1.menu.upload_method.dfu2Method.build.flash_offset=0x2000
GenF1.menu.upload_method.dfu2Method.upload.tool=maple_upload
GenF1.menu.upload_method.dfu2Method.build.bootloader_flags=-DBL_LEGACY_LEAF
```

注意最后那个宏 `-DBL_LEGACY_LEAF`——`LEAF` 就是 LeafLabs。**ST 官方内核里直接有以 LeafLabs 命名的编译开关**，用来打开那段兼容代码：

```c
/* libraries/SrcWrapper/src/stm32/bootloader.c */
#ifdef BL_LEGACY_LEAF
void dtr_togglingHook(uint8_t *buf, uint32_t *len)
{
  if ((*len >= 4) && (buf[0] == '1') && (buf[1] == 'E') && (buf[2] == 'A') && (buf[3] == 'F')) {
    NVIC_SystemReset();
  }
}
#endif
```

配套的主机端工具在 `Arduino_Tools` 里，`upload_reset.c` 的源码注释写得很老实：

> *This portion of code was written by Roger Clark. It was informed by various other pieces of code written by Leaflabs to reset their Maple and Maple mini boards.*

也就是：**ST 官方的上传工具，里面那段复位序列是抄 Leaflabs 的。**

### 好处与代价

好处是用户在 Arduino IDE 里选 `Maple DFU Bootloader 2.0`，点上传，剩下的全自动：

```
DTR/RTS 翻转 → 应用复位 → bootloader 枚举成 DFU → dfu-util 写入 → 回到应用
```

代价是三个：

1. **bootloader 得先刷一次。** 官方内核仓库里没有任何 `.bin`，文档指路到 Roger Clark 的仓库。刷的方法有两种：ST-Link（SWD），或者利用 F103 的 ROM 串口 bootloader（BOOT0 拉高 + PA9/PA10 + `stm32flash`）。
2. **Windows 上要装驱动。** `1EAF:0003` 不在 Windows 的驱动库里，得手动绑到 WinUSB/libusb。Arduino_STM32 给了个 `install_drivers.bat`（底层是 libwdi），或者用 Zadig。
3. **私有字节。** `1EAF` 这 4 个字节不属于任何 USB 规范。任何非 Arduino 的工具想烧这块板子，都得自己实现这个约定。

## 用 Cube 的话，这条路要自己走一遍

上面讲的都是 Arduino 生态里的事。如果用 CubeMX 直接写项目，这些都得自己做：

- 写一个 DFU bootloader 工程，把 `USBD_DFU_APP_DEFAULT_ADD` 从 `0x08008000` 改成自己要的偏移（8 KB 的话就是 `0x08002000`）。
- 用户工程从该地址起，改链接脚本和 `VTOR`。
- **自己设计触发方式**：在 CDC 的 `SET_CONTROL_LINE_STATE` 里数 DTR 翻转，翻够了就 `NVIC_SystemReset()`；或者在 ROM 里那种备份寄存器里写 magic，让 bootloader 读到就永久等待。

CubeMX 生成的 CDC 代码里，`USBD_CDC_Receive` 是个空壳，触发逻辑要自己填进去。

顺带一个有用的细节：主机开串口时会发 `SET_CONTROL_LINE_STATE`，所以「DTR 变了一次」不能单独作为烧录信号，否则你每次连串口都会把板子踢进 bootloader。翻转**多次**才能当作明确意图。

## 摊开看

| 芯片 | ROM 有 USB DFU | 插一根线能烧 |
| --- | --- | --- |
| F103C8 | 无（只有 USART1） | 不能，除非先刷 bootloader |
| F4 / G4 / L4 … | 有 | 能，按住 BOOT0 插线即可 |

| 路线 | 触发 | 代价 |
| --- | --- | --- |
| F103 ROM 串口 | BOOT0 跳线 | 要 USB-TTL，不是 USB 一把梭 |
| Cube 自建双工程 | 自己定 | bootloader 和应用都要自己写 |
| Maple / STM32duino bootloader | DTR 翻转 + `1EAF` | 先刷一次 bootloader + Windows 驱动 |

最后一行是 F103 上唯一被工具链认的现成方案。它的历史比 ST 官方内核还早，而 ST 官方内核选择把它接了下来。
