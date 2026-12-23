---
name: embedded-debug
description: "USE when creating firmware, checking pin assignments, and performing actual debugging and verification."
disable-model-invocation: true
---

# embedded-debug

记录嵌入式开发调试的工作流和项目偏好。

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

`.vscode/tasks.json` 作为 Source of Truth，agent 按 label 执行对应命令。

1. 如果已有 `.code-workspace` monorepo 体系，则各子目录就是根，任务放子目录自己的 `firmware/.vscode/tasks.json`，label 不用加前缀，VS Code 会显示成形如 `build (firmware)`。

2. 否则，默认只在仓库根写一份 `.vscode/tasks.json`，即使仓库下有多个子目录也不拆：

3. 配好任务

- 默认配好三个任务：`build`、`upload`、`monitor`，或者带目录前缀：`firmware: build`、`firmware: upload`、`firmware: monitor`。
- 每条任务用 `options.cwd` 指到子目录。
- 额外配一个 `isDefault` 的任务，来实现 build + upload + monitor 一键跑。

完成后，帮助其他 Agent 一眼清晰理解流程：把本 skill 的 `scripts/` 下的 `build.py`、`upload.py`，一起 `cp` 到 **工程根的 `scripts/`** ，调好再跑，不要直接跑 skill 里的那份。

### Notes

- 如果现在，电脑上还找不到嵌入式工具链配置，那么需要自行寻找并配置，参见[find-toolchain.md](references/find-toolchain.md)，把候选位置和安装入口告诉用户。
- CubeMX 的「生成代码」不放进任务，和 CMake 配置分开执行。
- upload 和 monitor 尽量交给工具链自己执行。
- 串口按产品字符串或 VID/PID 识别，默认不用 `COM3`、`ttyACM0` 这类会变化的端口号。端口被其他程序占用时，报错是「打不开」，不是「找不到」。
- **复位前串口通常没有输出**：先启动 monitor，再复位开发板，才能看到启动日志。

## 读网表

直接用 `easyeda-cli` skill 的 `lceda-pro`，在编辑器里取。刚打开工程时取不到，按这个顺序快抓：

1. `getReadyState()` 轮询到 `ready`（刚打开是 `notLoaded`）。
2. `getAllSchematicPagesInfo()` 取第一页，可能要轮询等它非空。
3. `openDocument(page.uuid)` 后跟 `waitForDocumentReady(page.uuid, 15000)`。
4. 工程和原理图已就绪时，直接：`getNetlistFile('netlist', 'JLCEDA')` 返回 file，`await file.text()` 得到 JSON：`components.<id>.props.Designator` 是位号，`pinInfoMap.<pin>.{number,name,net}` 是引脚。

### 串口识别

- 通用：`arduino-cli board list --format json`（包含 `vid` / `pid` / `serialNumber`）
- Windows：`Get-PnpDevice -Class Ports`；只取端口名用 `[System.IO.Ports.SerialPort]::GetPortNames()`；注册表中是 `reg query HKLM\HARDWARE\DEVICEMAP\SERIALCOMM`
- macOS：`/dev/cu.*`（不是 `tty.*`）
- Linux：`/dev/serial/by-id/`

## 项目结构偏好

参见：

- STM32 CubeMX：[stm.md](references/stm.md)
- PlatformIO：[platformio.md](references/platformio.md)
- ESP-IDF：[espressif-idf.md](references/espressif-idf.md)
