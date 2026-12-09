# ESP-IDF

## 样板

小智 `xiaozhi-esp32`：没有 `.vscode/tasks.json`，build、upload、monitor 直接在终端跑 `idf.py` 对应命令（见下面 build & upload & monitor 节），不为了套三个 label 把扩展桩抄进来。选板走 `idf.py menuconfig` 的 `BOARD_TYPE`。

## 引脚

在 `main/boards/<板>/config.h`，不在根目录另立 `pins.h`。

## build & upload & monitor

- `build`：`idf.py build`
- `upload`：`idf.py -p <口> flash`
- `monitor`：`idf.py monitor`（带口：`idf.py -p <口> monitor`）。不自己开串口读日志。

ESP-IDF 扩展生成的 tasks 是桩：`"command": "echo ${input:IDF_Build_Flash_Monitor}"`，真动作在 `inputs` 里由扩展执行。拷进工程的 `scripts/build.py`、`scripts/upload.py` 见到 `${input:` 直接退 2，这条 label 不能盲跑；真要用，把 `idf.py` 命令写死成新 label。

环境：`eim 0.23.2`（本机实测有 `eim run` / `eim list` / `eim install-drivers`），装 IDF 与驱动走 eim。

[TODO] 本节的 IDF 命令按小智工程与决策证据转述，本机没有 `idf.py` 未实跑；新工程第一次用前先在目标机 `idf.py --help` 核一次版本差异。

## 崩溃

- **ESP32**：`Guru Meditation Error: Core 0 panic'ed` → dump 里的 PC/LR → `xtensa-esp32-elf-addr2line -e build/firmware.elf <地址>`
