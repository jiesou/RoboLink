# 关于 USB DFU bootloader

rogerclarkmelbourne/STM32duino-bootloader @ df68980，7K 占 `0x08000000`，应用从 `0x08002000` 起。

相对上游只改了 RoboLink 的板型：12MHz 晶振（`XTAL12M`）、PC13 灯、PB2 无按键（改内部下拉，避免悬空一直停在 DFU）、GCC 10+ 加 `-fcommon`。

```sh
make generic-pc13 DEFINES="-DXTAL12M"
```

通过仓库根目录的 [VS Code 任务](../../../.vscode/tasks.json) 执行一次 `flash-bootloader`，应用固件更新走 `upload`。Arduino CLI 调用 STM32 core 自带的 `maple_upload.sh` 触发 DFU，再用随包的 `dfu-util` 写入。
