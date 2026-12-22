---
name: embedded-debug
description: "USE when 需要对目标板 build、upload、monitor、核对引脚或逐外设验证时。"
disable-model-invocation: true
---

# embedded-debug

## 外设调试流程

一次只处理一个外设或一个信号，验证通过后再做下一个。

1. 明确目标：这一步要观察哪个量的变化。
2. 先核对引脚：以原理图网表为准，检查代码里的引脚定义（`pins.h`、CubeMX 宏、`.ioc`、`config.h`）是否一致，不一致时按网表修改。读网表见下方。
3. 只改一处：一个外设一个文件，只提供 init/read/set 等简单接口；`main` 只负责按顺序调用，不写外设细节。
4. 构建和烧录：在工程根运行 `scripts/build.py`、`scripts/upload.py`，它们执行 `.vscode/tasks.json` 里对应的 label。
5. 观察：运行 `monitor` label；先启动监听，再复位开发板。agent 能自己观察的（串口输出、摄像头画面）就自己看；需要人配合的，先让用户准备好再开始。不写单元测试或断言层，也不要固定等待几十秒去抓输出。
6. 判断结果：看到数值或状态确实发生变化才算通过，例如灯亮灭切换、读数随操作变化、输入引脚电平翻转；只看到静止的值不算验证。通过后再做下一个外设。

如果观察不到变化，先回到第 2 步核对引脚和接线，再检查串口监听和复位时序，最后再怀疑代码。


## build & upload & monitor

入口：三个 label、两个脚本

`.vscode/tasks.json` 定死当前工程的实际工具链：每条 `"type": "shell"`，一条 label 一条命令。

- `build`：工程根的 `scripts/build.py`
- `upload`：工程根的 `scripts/upload.py`
- `monitor`：人在 VS Code 里跑，或把该条命令拿出来在终端跑

两个脚本的源头在本 skill 的 `scripts/` 下。新工程定死三个 label 时，把 `build.py`、`upload.py` 一起 `cp` 到工程根的 `scripts/`，不要直接跑 skill 里的那份

## 读网表

用 easyeda-cli skill 的 `lceda-pro`，在编辑器里用 JS 直接取，不落地成中间文件。刚打开工程时取不到，按这个顺序：

1. `getReadyState()` 轮询到 `ready`（刚打开是 `notLoaded`）。
2. `getAllSchematicPagesInfo()` 取第一页，可能要轮询等它非空。
3. `openDocument(page.uuid)` 后跟 `waitForDocumentReady(page.uuid, 15000)`。
4. `getNetlistFile('netlist', 'JLCEDA')` 返回 file，`await file.text()` 得到 JSON：`components.<id>.props.Designator` 是位号，`pinInfoMap.<pin>.{number,name,net}` 是引脚。不要用已弃用的 `getNetlist`。

工程和原理图已就绪时直接做第 4 步（实测 77 ms）。PowerShell 抓不到 `lceda-pro` 的 stdout，用 `| Out-String` 或重定向到文件。

## 构建、烧录与串口

- 如果现在还没有这套工具链配置，那么需要自行寻找并配置，参见[find-toolchain.md](references/find-toolchain.md)，把候选位置和安装入口告诉用户。。
- 工程工具链统一写在 `.vscode/tasks.json`：固定三个 label `build`、`upload`、`monitor`，每个任务一条 `"type": "shell"` 命令。新工程按平台写清楚，不要每次重新查找工具链。
- `scripts/build.py`、`scripts/upload.py` 的源文件在本 skill 的 `scripts/` 下。新工程要把它们复制到 **工程根目录的 `scripts/`** 。这样便方便直接调用 VSCode Tasks
- CubeMX 的「生成代码」不放进任务，和 CMake 配置分开执行。
- upload 和 monitor 尽量交给工具链自己执行。
- 串口按产品字符串或 VID/PID 识别，不要用 `COM3`、`ttyACM0` 这类会变化的端口号。端口被其他程序占用时，报错是「打不开」，不是「找不到」。
- **复位前串口通常没有输出**：先启动 monitor，再复位开发板，才能看到启动日志。

### 串口识别

- 通用：`arduino-cli board list --format json`（包含 `vid` / `pid` / `serialNumber`）
- Windows：`Get-PnpDevice -Class Ports`；只取端口名用 `[System.IO.Ports.SerialPort]::GetPortNames()`；注册表中是 `reg query HKLM\HARDWARE\DEVICEMAP\SERIALCOMM`
- macOS：`/dev/cu.*`（不是 `tty.*`）
- Linux：`/dev/serial/by-id/`

## 平台资料

- STM32 / CubeMX：[stm.md](references/stm.md)
- ESP32 / PlatformIO：[platformio.md](references/platformio.md)
- ESP32 / ESP-IDF：[espressif-idf.md](references/espressif-idf.md)
