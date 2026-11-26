# 关于 USB DFU bootloader

rogerclarkmelbourne/STM32duino-bootloader @ df68980，7K 占 `0x08000000`，应用从 `0x08002000` 起。

相对上游只改了 RoboLink 的板型：12MHz 晶振（`XTAL12M`）、PC13 灯、PB2 无按键（改内部下拉，避免悬空一直停在 DFU）、GCC 10+ 加 `-fcommon`。

```sh
make generic-pc13 DEFINES="-DXTAL12M"
openocd -f interface/cmsis-dap.cfg -f target/stm32f1x.cfg \
  -c "program bootloader/generic_boot20_pc13_12m.bin 0x08000000 verify reset exit"
```

一次性烧进去即可，之后都走 `tools/flash_usb.py`。
