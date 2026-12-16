# embedded-debug

一份 skill、两个脚本、三个 label：从「手里有块板子」走到「第一版固件跑起来，逐外设验过」。

## 一份 skill

`skills/embedded-debug/SKILL.md`，正文要求很简短；按样板表三行拆三份 references，样式完全一致（样板 / 引脚 / build & upload & monitor / 崩溃四节同序）：`stm.md`、`platformio.md`、`espressif-idf.md`。

它不排流程，是散装的事实：图纸、平台、引脚、外设层、build/upload/monitor、验、崩溃，卡在哪读哪段。

## 平台

跟着工程现有的工具链走

空白工程才选平台，按用户工程习惯；用户没指定，才按主控定。

## 任务入口

`.vscode/tasks.json` 不追求跨平台。agent 照当前工程的实际工具链把它定死，一条 label 一条命令，`"type": "shell"`。

三个固定 label：`build`、`upload`、`monitor`。

`scripts/build.py` 跑 `build`，`scripts/upload.py` 跑 `upload`：按 label 取命令、展开 `${workspaceFolder}`、在工程根执行、原样转发退出码。找不到 label 退 2 并提示先写 tasks.json，不猜工具链。

扩展生成的 label 不能盲跑：ESP-IDF 扩展给的是 `"command": "echo ${input:IDF_Build_Flash_Monitor}"`，真动作在 `inputs` 里由扩展执行。

## 串口

不引 pyserial，也不自己开串口。monitor 与 upload 都交工具链自己：`pio device monitor`、`idf.py monitor`、`arduino-cli monitor -p <口>`、`arduino-cli upload`。

- 三平台：`arduino-cli board list --format json`（带 `vid` / `pid` / `serialNumber`）
- Windows：`Get-PnpDevice -Class Ports`；只要名字用 `[System.IO.Ports.SerialPort]::GetPortNames()`；最底层 `reg query HKLM\HARDWARE\DEVICEMAP\SERIALCOMM`
- macOS：`/dev/cu.*`（不是 `tty.*`）
- Linux：`/dev/serial/by-id/`

认口按产品串或 VID/PID，不按 `COM3` / `ttyACM0`：号会变。

驱动按芯片装，不为了一颗 CH340 去装整套工具链：CH340/CH343 用 WCH 的 CH341SER 安装包，CP210x 用 Silicon Labs 的 VCP 包。口被别的程序占着（串口助手、另开的 monitor）时报的是「打不开」，不是「找不到」。

`firmware/scripts/flash_usb.py`（termios + by-id）留作没装 arduino-cli 的退路，不进 skill 正文。

## 判据

判据是原则，不是逐外设的清单：验一个外设，验的是「它会变」，不是「它停在哪」。看到变化才算过，没看到就是没验。

- 观察者默认是 Agent：Agent 能自己看的（串口流、画面）就自己看，不推给人。

- 输出要切换：灯要高低电平来回翻，继电器要吸合再释放，WS2812 要每种颜色过一遍。只亮一次、只停在开或关，不算验过。
- 输入要实时流出来：数据持续从串口出，按钮一按，那一路立刻从 1 变 0。
- 不许守候：“监听30秒XXX数据”没有意义，浪费时间而且你大概率抓不到

- 要人配合的先提醒：要人摆摄像头，先让用户弄好再开始。
- 靠画面观察的，开工前先确认 vision 那条路走得通（skill 可用），走不通就换别的观察手段，别验到一半才发现看不见。

实现（怎么把串口实时摆到人眼前）另定。

## 真相来源

板子只有立创 CLI：`lceda-pro open --path`，网表即引脚事实。

引脚跟着工程已有的引脚文件走：小工程是 `include/pins.h`，IDF 工程（小智）是 `main/boards/<板>/config.h`。`.ioc` 的 `GPIO_Label` 与这些文件都是图纸的影子。STM 不另写 `pins.h`：CubeMX 把 label 变成 `XXX_Pin` / `XXX_GPIO_Port` 宏。

CubeMX 的「生成代码」不做成任务，与 CMake 的 generate 分开。

## Examples 演练场 待实现

- STM32 + CubeMX + CMake：自举硬件中间件-本仓 `firmware/Core/Src/app_main/` 及其 `hal/` 子目录
- STM32 + CubeMX + CMake：`~/Documents/dev/Projects/PlatformIOProjects/STMatrix32`
- ESP32 + PlatformIO：`~/Documents/dev/Projects/PlatformIOProjects/ESPCanvas`
- ESP32 + IDF：小智 `xiaozhi-esp32`（引脚在 `main/boards/<板>/config.h`，选板走 `idf.py menuconfig` 的 `BOARD_TYPE`，没有 tasks.json）

## 基于实战优化 Skill

skill 改完用干净 session 走一遍，不是自己读一遍：

```bash
cd <工程> && HOME=/tmp/agents/skill-home dsh headless --approval-policy never "<任务>"
```

`HOME` 指到空目录，全局技能池消失，只剩工程内 `.agents/skills/` 那一份；`--json` 把整条事件流落下来回看。卡住的位置就是 skill 的漏，补完重跑，直到新 session 一遍过。

## 证据

- 本机实测：`dsh headless --approval-policy never "…"` 一次性返回；工程内 `.agents/skills/probe-skill/SKILL.md` 会被发现；`HOME=<空目录>` 时只剩这一份
- `lceda-pro --help` 自带提示：PowerShell 抓不到它的 stdout，要 `| Out-String` 或 `Start-Process -Wait -RedirectStandardOutput`
- ESP-IDF 扩展生成的 `tasks.json` 桩、`eim 0.23.2`（`eim run`/`eim list`/`eim install-drivers`）、`arduino-cli 1.6.0` 的 `board list` / `monitor`、`pio device monitor`：本机实测
- `ESPCanvas`（1384 行、11 对外设文件）、`Playground/xiaozhi-esp32`（`main/boards/*/config.h`、`Kconfig.projbuild` 的 `BOARD_TYPE`、`.vscode` 里无 tasks.json）、`ElectricMeterDevice/.vscode/tasks.json`、`RobotCar-T1-MicroROS-IDF/.vscode/tasks.json`
