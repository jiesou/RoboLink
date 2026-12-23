# embedded-debug

设计遵循[Agent Skill 设计要点](../research/agent-skill-design.md)。

一份 skill、两个脚本、三个 label：从「手里有块板子」走到「第一版固件跑起来，逐外设验过」。

## 一份 skill

`skills/embedded-debug/SKILL.md` 写工作方法和流程，不是命令清单：

- 主线是一次验证一个外设：明确目标 → 核对网表和代码引脚定义 → 只改一处 → build/upload → monitor 观察 → 看到状态变化才算通过。观察不到变化时，先重新核对引脚和接线，再检查串口监听和复位时序，最后再检查代码。
- 正文保留工程工具链的约定：三个 label、脚本只执行 tasks.json 中的命令、扩展生成的占位任务要报错退出、串口按产品信息识别、先启动监听再复位。
- 串口识别写在正文；各平台差异放在三份 reference：`stm.md`、`platformio.md`、`espressif-idf.md`，只写平台特有内容和注意事项，不写模板代码，不再按统一四节组织。
- `find-toolchain.md` 只在找不到工具链时使用，不属于日常步骤。

核对网表不是新工程才做的步骤：新工程和已有工程走同一条流程，调试外设和排查引脚错误都先查网表。

## 平台

跟着工程现有的工具链走

空白工程才选平台，按用户工程习惯；用户没指定，才按主控定。

## 任务入口

`.vscode/tasks.json` 不追求跨平台。agent 照当前工程的实际工具链把它定死，一条 label 一条命令，`"type": "shell"`。

单工程三个固定 label：`build`、`upload`、`monitor`。已有 `.code-workspace` 时任务放子目录自己的 `.vscode/tasks.json`，label 不加前缀；否则只在仓库根写一份 `.vscode/tasks.json`，多个子目录的 label 加目录前缀（`firmware: build`），每条任务用 `options.cwd` 指到子目录。VS Code 只读打开文件夹根下的 `.vscode/tasks.json`，不向上、向下找。

`scripts/build.py` 默认跑 `build`，`scripts/upload.py` 默认跑 `upload`，也可把 label 作为参数传入：按 label 取命令、展开 `${workspaceFolder}`、按 `options.cwd` 在工程根执行、原样转发退出码。找不到 label 退 2 并提示先写 tasks.json，不猜工具链。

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

原理图引脚以立创 EDA 的网表为准，通过 `lceda-pro` 读取。

网表通过 `lceda-pro invoke` 在编辑器里用 JS 直接读，不落地成中间文件：复用已有会话，或 `open --headless true` 新开工程会话；等到 `getReadyState()` 为 `ready` 且原理图页列表非空后，打开第一页并调用 `waitForDocumentReady`，再调用 `sch_ManufactureData.getNetlistFile('netlist','JLCEDA')` 取 `file.text()`。返回的 JSON 中，器件位号在 `components.<id>.props.Designator`，引脚信息在 `components.<id>.pinInfoMap.<pin>.{number,name,net}`。自己新开的 headless 会话用完 `session close` 关掉。

代码中的引脚定义沿用工程已有文件：小工程是 `include/pins.h`，IDF 工程（小智）是 `main/boards/<板>/config.h`；STM32 不另写 `pins.h`，CubeMX 会把 `.ioc` 的 `GPIO_Label` 生成成 `XXX_Pin` / `XXX_GPIO_Port` 宏。这些文件都需要和网表核对。

CubeMX 的「生成代码」不做成任务，与 CMake 的 generate 分开。

## Examples 演练场 待实现

当前版本参见 README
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
- 本机实测：RoboLink 工程直接读网表得到 140 个器件；`X4_IN` 连到 U7 pin 10 = PA0，与 `.ioc` label 不一致的待办一致；原理图已打开时再次查询耗时 77 ms
- `lceda-pro` 4.1.128 实测：`sch_Netlist.getNetlist` 已 deprecated，改用 `sch_ManufactureData.getNetlistFile`；`openDocument` 后要 `waitForDocumentReady`；`open` 返回后工程先是 `notLoaded`，轮询 `getReadyState()` 到 `ready` 后再轮询原理图页列表
- `ESPCanvas`（1384 行、11 对外设文件）、`Playground/xiaozhi-esp32`（`main/boards/*/config.h`、`Kconfig.projbuild` 的 `BOARD_TYPE`、`.vscode` 里无 tasks.json）、`ElectricMeterDevice/.vscode/tasks.json`、`RobotCar-T1-MicroROS-IDF/.vscode/tasks.json`
