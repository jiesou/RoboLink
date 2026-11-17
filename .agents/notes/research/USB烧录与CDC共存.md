# USB 烧录与 CDC 共存（研究，不代表事实）

> 本文是调研与推演记录，不作为项目事实依据。代码片段来自 upstream 原文，结论部分为推演，落地前需实测。

## 触发通路

F103 只有一个 FS USB 设备外设，PA11/PA12 固定。CDC 与 DFU 不能同时在线，只能分时复用同一个口：

```text
app 跑 CDC ACM（VID/PID 是应用自己的）
  └ 主机在同一个 CDC 连接上：DTR/RTS 翻转序列 + bulk OUT 写 "1EAF"
      └ 应用层解析到 "1EAF" → NVIC_SystemReset()
          └ 0x08000000 的 DFU bootloader 起跑，枚举成 0x1EAF:0x0003
              └ dfu-util 走 DFU 1.1 写入 flash 0x08002000
                  └ bootloader 复位回 app，CDC 重新出现
```

唯一非标准的只有 bulk 端点上的 4 字节 `"1EAF"`；DTR/RTS 是标准 CDC 类请求 `SET_CONTROL_LINE_STATE`，不涉及任何物理引脚。

出厂 ROM 里没有 USB 烧录（AN2606：F10xxx 系统存储器 bootloader 只支持 USART1），flash 里的 bootloader 必须先用 SWD 或 ROM 串口烧进去一次。

## bootloader：rogerclarkmelbourne/STM32duino-bootloader

从源码读到的关键事实。

上传目标：官方 core `boards.txt` 里 `Maple DFU Bootloader 2.0` 对应 `upload.altID=2`，该 alt setting 的字符串是 `Upload to Flash 0x8002000`。bootloader 8 KB 占 `0x08000000`，应用区 `0x08002000`。

alt setting 一览：

| altID | 落点 | 说明 |
| --- | --- | --- |
| 0 | RAM | 上传到 RAM，不落 flash |
| 1 | `0x08005000` | 老版 Maple 布局 |
| 2 | `0x08002000` | 8 KB bootloader 布局 |

DFU 描述符：`bcdUSB=0x0100`、`bcdDFUVersion=0x0110`、`bmAttributes=0x03`（CanDnload + CanUpload，**无 WillDetach**）、`DetachTimeOut=255`、`bMaxPacketSize0=64`、三个 alt setting 均 `bNumEndpoints=0`（控制端点直传，不用 bulk）。

`wTransferSize` 不是常量，`usb.c` 里按芯片 flash 容量现场算：

```c
wTransferSize = getFlashPageSize();   // hardware.c
// 容量 > 128K 返回 0x800，否则 0x400
```

C8T6 是 64 KB，取 **1024 字节**。`maple_desc.c` 里 `dummyTransferSize = 0x800` 只是初值，枚举前被覆写。

决定「留在 DFU」还是「跳 app」：只有 `BKP_DR10`、无有效 app、按住按键三种输入，**不监听 DTR**。

```c
switch (checkAndClearBootloaderFlag()) {      // 读 BKP_DR10
  case 0x01: no_user_jump = TRUE; break;      // 0x424C → 永久等待
  case 0x02: dont_wait   = TRUE; break;       // 刚上传完 → 直接跳
  default:
    if (!checkUserCode(0x08005000) && !checkUserCode(0x08002000)) no_user_jump = TRUE;
    else if (readButtonState()) no_user_jump = TRUE;
}

if (!dont_wait) {
  while ((delay_count++ < BOOTLOADER_WAIT) || no_user_jump) {
    if (dfuUploadStarted()) dfuFinishUpload();
  }
}
jumpToUser(0x08002000);   // 优先 app v2，再退 0x08005000
```

`BOOTLOADER_WAIT` 默认 30、`FASTBOOT` 变体 6，文件头注释写的是「2 second timeout then jump to user code」。**应用层复位后，主机只有这约 2 秒窗口配上 DFU 设备**，没配上 bootloader 就跳回 app，重按一次门铃即可。

跳 app 前会拆 USB：

```c
void jumpToUser(u32 usrAddr) {
    flashLock();
    usbDsbISR();
    nvicDisableInterrupts();
#ifndef HAS_MAPLE_HARDWARE
    usbDsbBus();          // 把 PA12 切普通推挽输出拉低，强制主机看到断开
#endif
    systemReset();
    setMspAndJump(usrAddr);
}
```

`systemHardReset()` 只写 `SCB->AIRCR = AIRCR_RESET_REQ`。

## 触发序列：stm32duino/Arduino_Tools

`src/upload_reset/unix/upload_reset.c`，源码注释写明由 Roger Clark 参考 Leaflabs Maple 写成：

```c
setRTS(false); setDTR(false); setDTR(true);
usleep(50000);
setDTR(false); setRTS(true); setDTR(true);
usleep(50000);
setDTR(false);
usleep(50000);
write(fd, "1EAF", 4);
```

Windows 版 `src/upload_reset/win/upload_reset.c` 时序同构（`Sleep(50)`），靠 `PurgeComm` 保证 `"1EAF"` 不被清掉。

`maple_upload.sh` 的调用顺序：

```sh
upload_reset <port> 750          # 750ms 是复位后等 dfu-util 的延迟
dfu-util.sh -d 1eaf:0003 -a 2 -D <bin> -R   # 失败退避重试 5 次
# 之后轮询等串口设备节点回来，确认 app 已起
```

## 接收侧：官方 core 的判定条件

`libraries/USBDevice/src/cdc/usbd_cdc_if.c`：

```c
case CDC_SET_CONTROL_LINE_STATE:
  dtrState = (CDC_DTR_enabled) ? (wValue & CLS_DTR) : true;
  rtsState = wValue & CLS_RTS;
#ifdef DTR_TOGGLING_SEQ
  dtr_toggling++;            /* 数 DTR 翻转，不是为了携带信息 */
#endif
  break;
```

```c
static int8_t USBD_CDC_Receive(uint8_t *Buf, uint32_t *Len)
{
#ifdef DTR_TOGGLING_SEQ
  if (dtr_toggling > 3) {    /* 翻满 4 次之后到的数据块才交给 hook */
    dtr_togglingHook(Buf, Len);
    dtr_toggling = 0;
  }
#endif
  ...
}
```

`libraries/SrcWrapper/src/stm32/bootloader.c`（`-DBL_LEGACY_LEAF`）：

```c
void dtr_togglingHook(uint8_t *buf, uint32_t *len)
{
  if ((*len >= 4) && (buf[0] == '1') && (buf[1] == 'E') && (buf[2] == 'A') && (buf[3] == 'F')) {
    NVIC_SystemReset();
  }
}
```

`-DBL_HID` 变体则先写备份域再复位，bootloader 读到 magic 永久等待，没有时间窗：

```c
enableBackupDomain();
setBackupRegister(HID_MAGIC_NUMBER_BKP_INDEX, HID_MAGIC_NUMBER_BKP_VALUE);
NVIC_SystemReset();
```

## DTR/RTS 翻转为什么不能单独触发

`SET_CONTROL_LINE_STATE` 的载荷只有 DTR + RTS 两个 bit，语义是「主机打开/关闭串口」。主机每次 open 串口都会发，设备无法与「请进 DFU」区分，所以必须叠一个额外信号。ESP32 那种「拉一下 DTR 就行」靠的是物理接在 EN/IO0 引脚上、做时序组合，F103 板上没有这层硬件。

## Cube 路线对照

- STM32CubeF1 的 USB Device Library 里 DFU 类只有 `USBD_DFU_APP_DEFAULT_ADD = 0x08008000`（默认预留 32 KB），要做 8 KB bootloader 得改这个常量。
- 该类的配置描述符写死 `bNumInterfaces: 1`、`bmAttributes=0x0B`（DFU 模式，protocol `0x02`），没有 DFU runtime 模式，也没有 IAD 支持。
- CubeMX 的 `USB_DEVICE-v2.0_Cube_Modes.xml` 里 USB 类组是 `ModeLogicOperator Name="XOR"`，同一个 FS IP 只能选一个类；UM1718 原文：*"Other standard descriptors (configuration, interface) are hard-coded in the same file preventing support of USB composite devices."*
- 所以 Cube 侧要实现 CDC + DFU 复合（含 `DFU_DETACH` 标准路径）需要手改描述符和类结构体，中间件不提供。

## 应用层移植要点（推演）

### 数据路径核对

`"1EAF"` 走 **OUT 端点 1**（CDC bulk OUT），由 `USBD_LL_DataOutStage(epnum=1)` 分发到 `USBD_CDC_Receive`，与 EP0 setup 包无关。EP0 那条路只到 `USBD_ParseSetupRequest` 把 8 字节拷进 `pdev->request` 为止，`SET_CONTROL_LINE_STATE` 的 `wLength = 0` 没有数据阶段。所以 core 的触发条件是干净的，不依赖任何未定义行为。

比对两边的 USB 核心：`stm32duino/Arduino_Core_STM32/system/Middlewares/ST/STM32_USB_Device_Library/Core/Src/usbd_core.c` 与 `STMicroelectronics/stm32_mw_usb_device/Core/Src/usbd_core.c` 完全相同（`diff` 无输出），Cube 工程用的和 Arduino core 用的是同一份代码，不存在移植差异。

触发条件只在「严格」与「宽松」上分档：

| 条件 | 触发前提 | 误触发风险 |
| --- | --- | --- |
| 官方 core | DTR 翻 4 次，且下一个数据块的前 4 字节是 `1EAF` | 极低 |
| 翻满 4 次即复位 | 只数 DTR 翻转 | 低 |

主机侧 `upload_reset` 末尾在第三次 `usleep(50ms)` 之后立刻 `write(fd,"1EAF",4)`，所以 DTR 第 4 次翻转必然早于该数据块到达。放宽条件下那 4 字节落在复位之后，不会进入应用缓冲区。

实测方式：把 `SET_CONTROL_LINE_STATE` 的计数和收到的字节打印到串口，跑一次 `upload_reset`，确认计数正好 4、`1EAF` 到达时机。

### 现有工程缺的东西

- `Core/Src/main.c` 已调 `MX_USB_PCD_Init()`，但工程里没有 `usbd_cdc_if.c` / `usbd_cdc.c` / `usbd_desc.c`，也没有 `STM32_USB_Device_Library` 中间件目录，USB 目前只是初始化、没有设备类。CDC 需要先在 CubeMX 里选 `Communication Device Class (Virtual Port Com)` 重新生成。
- `RoboLink.ioc` 时钟与本方案匹配：HSE 12 MHz ×6 = 72 MHz，`USBPrescaler=RCC_USBCLKSOURCE_PLL_DIV1_5` → 48 MHz，无需改动。
- `STM32F103xx_FLASH.ld` 现在是 `FLASH ORIGIN = 0x8000000, LENGTH = 64K`，用 bootloader 时要连同 `SCB->VTOR`、启动文件里的向量表地址一起挪到 `0x08002000`。
- `Core/Src/stm32f1xx_it.c` 里 `USB_LP_CAN1_RX0_IRQHandler` 的解引用由 `USE_HAL_PCD_REGISTER_CALLBACKS` 控制，不动 USB 栈就不用管。

## 参考

- bootloader：`rogerclarkmelbourne/STM32duino-bootloader`（`main.c`、`hardware.c`、`usb.c`、`usb_descriptor.c`、`config.h`、`usb.h`、`dfu.c`）
- 主机端：`stm32duino/Arduino_Tools`（`src/upload_reset/unix/upload_reset.c`、`src/upload_reset/win/upload_reset.c`、`maple_upload.sh`）
- 接收侧：`stm32duino/Arduino_Core_STM32`（`libraries/USBDevice/src/cdc/usbd_cdc_if.c`、`libraries/SrcWrapper/src/stm32/bootloader.c`、`boards.txt`、`platform.txt`）
- 规格：AN2606（F10xxx 系统存储器 bootloader 只支持 USART1）、AN3156（STM32 USB DFU 协议）、UM1718（CubeMX，不支持 USB 复合设备）
