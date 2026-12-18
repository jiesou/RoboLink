---
name: embedded-debug
description: "USE when 需要对目标板 build、upload、monitor 或逐外设验证时。"
disable-model-invocation: true
---

# embedded-debug

## build & upload & monitor

入口：三个 label、两个脚本

`.vscode/tasks.json` 定死当前工程的实际工具链：每条 `"type": "shell"`，一条 label 一条命令。

- `build`：工程根的 `scripts/build.py`
- `upload`：工程根的 `scripts/upload.py`
- `monitor`：人在 VS Code 里跑，或把该条命令拿出来在终端跑

两个脚本的源头在本 skill 的 `scripts/` 下。新工程定死三个 label 时，把 `build.py`、`upload.py` 一起 `cp` 到工程根的 `scripts/`（目录没有就先建），不要直接跑 skill 里的那份；之后改脚本改 skill 里那份，再拷过去，别两边各改一份。拷进工程之后：以脚本所在目录的上一级为工程根，按 label 取命令，展开 `${workspaceFolder}`，在工程根执行，原样转发退出码。找不到 label 或文件退 2 并提示先写 tasks.json，不猜工具链。

- 扩展生成的桩不能盲跑：ESP-IDF 扩展写的是 `"command": "echo ${input:...}"`，真动作在 `inputs` 里由扩展执行。脚本见到 `${input:` 直接退 2，把真命令写死进 label，或直接在终端跑工具链原命令。
- CubeMX 的「生成代码」不做成任务，与 CMake 的 generate 分开，见 [stm.md](references/stm.md)。
- [TODO] 脚本不处理 `options.env` / `options.cwd`（本仓 tasks.json 的 PATH 就在 env 里），命令依赖它们为空时先改写成自带全路径再定死；Windows 下 `shell=True` 走 cmd，powershell 的命令另写一版。

## 串口

monitor 与 upload 都交工具链自己跑，不引 pyserial、不自己开串口：`pio device monitor`、`idf.py monitor`、`arduino-cli monitor -p <口>`、`arduino-cli upload`。

认口按产品串或 VID/PID，不按 `COM3` / `ttyACM0` 这类号——号会变。

- 三平台：`arduino-cli board list --format json`（带 `vid` / `pid` / `serialNumber`）
- Windows：`Get-PnpDevice -Class Ports`；只要名字用 `[System.IO.Ports.SerialPort]::GetPortNames()`；最底层 `reg query HKLM\HARDWARE\DEVICEMAP\SERIALCOMM`
- macOS：`/dev/cu.*`（不是 `tty.*`）
- Linux：`/dev/serial/by-id/`

- **设备复位前，串口通常一片空白。** 先起 monitor（或已有稿的后台守护进程，退路见 [stm.md](references/stm.md)），再复位一次目标板，才看得到启动输出。
- 驱动按芯片装，不为了一颗 CH340 去装整套工具链：CH340/CH343 用 WCH 的 CH341SER 安装包，CP210x 用 Silicon Labs 的 VCP 包，ESP-IDF 环境用 `eim install-drivers`。口被别的程序占着时报的是「打不开」，不是「找不到」。

## 引脚真相

板子只有立创 CLI：`lceda-pro open --path <工程>`，网表即引脚事实。PowerShell 抓不到它的 stdout，要 `| Out-String` 或 `Start-Process -Wait -RedirectStandardOutput`。工程里已有的引脚文件是图纸的影子，与网表对不上时以网表为准：

- 小工程：`include/pins.h`
- IDF 工程：`main/boards/<板>/config.h`
- STM32 不另写 `pins.h`：CubeMX 把 `.ioc` 的 GPIO_Label 变成 `XXX_Pin` / `XXX_GPIO_Port` 宏

[TODO] `lceda-pro` 用哪条命令导出网表/引脚还没定（`open --path` 只开会话）；定下来前以工程现有引脚文件 + `.ioc` 为准。

## 逐外设判据

不写测试、不建断言层。只写这一步该看到什么，看到就过；缺项算没验。

- I2C 器件：扫出地址表，读数随动作变（agent 读设备打印）
- 继电器/通道：吸合声 + 负载电流变化（人 + agent）
- 灯、蜂鸣器：亮/响（人看一眼）
- 数字输入：短接后读回翻转（人配合一次）
- USB CDC：枚举出产品串 + 启动行（agent 读打印）
- ADC 采样：与万用表同量级（人一次）

## 按工具链读 references

- 工具在哪、怎么装（CubeMX / IDF / PIO / 构建工具）：[toolchain.md](references/toolchain.md)
- STM32 / CubeMX / CMake：[stm.md](references/stm.md)
- ESP32 · PlatformIO：[platformio.md](references/platformio.md)
- ESP32 · IDF（`idf.py`、eim、扩展生成的 tasks）：[espressif-idf.md](references/espressif-idf.md)
