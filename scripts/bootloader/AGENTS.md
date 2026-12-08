# 关于 USB DFU bootloader

rogerclarkmelbourne/STM32duino-bootloader @ df68980，7K 占 `0x08000000`，应用从 `0x08002000` 起。

相对上游只改了 RoboLink 的板型：12MHz 晶振（`XTAL12M`）、PC13 灯、PB2 无按键（改内部下拉，避免悬空一直停在 DFU）、GCC 10+ 加 `-fcommon`。

```sh
make generic-pc13 DEFINES="-DXTAL12M"
openocd -f interface/cmsis-dap.cfg -f target/stm32f1x.cfg \
  -c "program scripts/bootloader/generic_boot20_pc13_12m.bin 0x08000000 verify reset exit"
```

一次性烧进去即可。之后的固件走 Arduino CLI：

```sh
arduino-cli upload -p /dev/ttyACM1 \
  -b STMicroelectronics:stm32:GenF1:upload_method=dfu2Method \
  --input-file build/Release/RoboLink.bin
```

这条命令会用 STM32 core 自带的 `maple_upload.sh` 敲 DTR 进 DFU，再由它包里的 dfu-util 写入。没装 arduino-cli 时用 `scripts/flash_usb.py`，它只做 DTR 触发加系统 dfu-util。
