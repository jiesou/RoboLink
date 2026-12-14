# RoboLink

`#嘉立创EDA AI生态热身赛`

RoboLink 是一个 Skill：Agent 通过命令控制硬件，实现 Agent in the Loop 闭环全自动硬件调试。

让 Agent 可以：

- 开关继电器
- 对板子上下电
- 看板子在耗多少电
- 摄像头监看（USB上插就行）

## 它解决什么

实现硬件设计，最难的往往是上电验证：从焊好板子到能跑通程序的过程

1. 硬件+原理图+代码聚合少：
  AI适合做跨学科领域的问题定位，但在嘉立创EDA 4.0诞生前，缺乏合适的工具让AI直接读原理图，需要人工提供硬件连接信息
2. 闭环弱：
  AI无法确定板子是否的确跑起来了。但代码能编译，读串口通，负载不一定运作，电机不一定转起来
3. 控制少：
  AI一般可以通过CLI工具来烧录MCU。但板子跑飞，或者烧录需要特殊控制，没法实现硬reset

让AI可以从用户的问题描述入手，结合

- 嘉立创CLI和.eprj3
- 摄像头视觉输入
- 改代码 -> 烧录 -> 读串口 闭环

来自主推断硬件问题，解决软件问题，直到板子调通

## 路线图

- code-video 视频
- 公开存储库

## 研发过程

本项目由 Agent 主导开发，过程记录原样保留在 `.agents/notes/`：

- [decisions/](.agents/notes/decisions/)：定下来的设计决策
- [research/](.agents/notes/research/)：决策前的调研

## Skills

- [embedded-debug](skills/embedded-debug/SKILL.md)：对目标板 build、upload、monitor 或逐外设验证时用
- [device-vision](skills/device-vision/SKILL.md)：用 USB 摄像头看板子画面，或判断画面有没有变化时用
- robolink：开关继电器、上下电、测电流、读输入；板载固件直接出标准 MCP，见 [.agents/notes/decisions/板载MCP.md](.agents/notes/decisions/板载MCP.md)

## Examples

- STM32：本仓 `Core/Src/app_main/` 加 `app_main/hal/`
- ESP32 · PIO：`ESPCanvas`（esp32dev，11 对外设文件，`xxx_init()` + `xxx_update()`，`main` 只串流程）
- ESP32 · IDF：小智 `xiaozhi-esp32`（引脚在 `main/boards/<板>/config.h`，选板走 `idf.py menuconfig` 的 `BOARD_TYPE`，没有 tasks.json）

## 硬件中间件

Skill 要落到实物上，需要一块板子替它动手。

此前为了让AI调板子，用单独的USB继电器模块（参考 https://github.com/xboot/aidbg），但是它需要手工飞两根线来让AI能通过继电器模块来开关板子的上下电，实在是太麻烦了，而且让桌面变得很乱。

所以把 Skill 要用的能力做成一块板子：

- CH0~CH2：继电器干触点，对外伴生 USB-A 口与端子
- CH3：MOSFET 低边开关，给目标板上下电
- 每通道一颗 INA226，测电压电流
- X0~X3 光耦数字输入，X4 电压采样
- CH334R USB 扩展，3 路对外，1 路内接 STM32F103 主控
- 主控跑 USB CDC，Agent 从这一个口收发命令

可兼作：

- Agent-Native的PLC（不能砍，面向制造业乃至具身智能研发）
- USB转GPIO
- USB扩展器

全板非隔离共地；跳线打到 VIN 档时 USB-A 口是 5~36V 非标准输出，勿插标准 USB 设备。

电源拓扑、端子排布、跳线档位见 [.agents/notes/decisions/电源拓扑.md](.agents/notes/decisions/电源拓扑.md) 与 [通道与端子.md](.agents/notes/decisions/通道与端子.md)。

SolidCraft 纯 Agent 设计的外壳见 `3d/RoboLink_外壳_壁厚1.6.sc`。

### 固件与烧录

主要逻辑： `Core/Src/app_main`
硬件层： `Core/Src/app_main/hal`
USB：板载 USB 口跑 CDC 虚拟串口，同一口可触发 DFU 烧录

应用固件平时跑USB CDC。要烧录时，主机通过同一个 CDC 连接触发复位，应用跳进 flash 里的 DFU bootloader，由 dfu-util 写入。只连一根 USB 线。

- Bootloader：`rogerclarkmelbourne/STM32duino-bootloader`，8 KB 占 `0x08000000`，应用区 `0x08002000`，DFU 设备 `0x1EAF:0x0003`，上传用 alt setting 2。
- 首次烧 bootloader 用 SWD 或 ROM 串口（BOOT0 拉高 + PA9/PA10），一次性。
- 主机侧按 `Arduino_Tools` 的 `upload_reset` 时序：DTR 翻 4 次，间隔 50ms，再写 `1EAF`。
- 应用固件从 `0x08002000` 起：`STM32F103xx_FLASH.ld` 的 `FLASH ORIGIN`、启动文件向量表地址、`SystemInit()` 里的 `SCB->VTOR` 一起改。
- 工具：Arduino IDE（Board `Generic STM32F1` → Blue Pill F103C8，USB support 选 `CDC (generic 'Serial' supersede U(S)ART)`，Upload method 选 `Maple DFU Bootloader 2.0`）；PlatformIO（`upload_protocol = dfu`，`build_flags` 保留 `-DBL_LEGACY_LEAF`）；手工翻转4次DTR，即 `scripts/flash_usb.py`。
- 开发工具链参见 `.vscode/*` 为唯一真相

## Licenses

- 代码：MIT，[LICENSE](LICENSE)
- 文档：CC BY 4.0，[LICENSE-docs](LICENSE-docs)
- 硬件：CERN-OHL-P v2，[LICENSE-hardware](LICENSE-hardware)
