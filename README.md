# RoboLink

> 项目参与了[#嘉立创 AI 生态热身赛](https://oshwhub.com/activities/ai-hardware-tool-ecosystem)。

RoboLink 的核心是 `embedded-debug`，一个面向嵌入式板卡上电验证的 Agent Skill。

## [Skills](skills/)

### [`embedded-debug`](skills/embedded-debug/SKILL.md)

智能体根据问题描述、立创 EDA 工程（`.eprj3`）和固件定位故障，通过改代码、烧录、读串口和验证外设调通目标板。

### [`device-vision`](skills/device-vision/SKILL.md)

用 USB 摄像头观察实物表现，检查 LED、屏幕或负载有无变化。

### [`control-device`](skills/control-device/SKILL.md)

通过[硬件中间件](#硬件中间件)上的 MCP 给目标板上下电、读写开关量并读取电压和电流。

## 硬件中间件

RoboLink 是一块开源 USB I/O 测量与控制板，带三路继电器输出、一路 MOSFET 低边开关、四路数字输入和一路电压采样，并通过 INA226 测量输出电压和电流。见[原理图和 PCB](hardware/)及[接线说明](.agents/notes/decisions/通道与端子.md)。

在桌面版 Chrome 或 Edge 打开[网页控制台](skills/control-device/references/index.html)（站点：<https://jiesou.github.io/RoboLink/skills/control-device/references/index.html>）。点「连接设备」并选择 RoboLink 串口。连接时只读取状态。使用 CLI 或烧录前先断开网页连接。

Linux 下用 `ls /dev/serial/by-id/usb-RoboLink_*` 找串口。`lsusb` 的短列表使用 USB ID 数据库，通常把共享的 `0483:5740` 显示为 STMicroelectronics Virtual COM Port。用 `lsusb -v -d 0483:5740` 查看 `iProduct`（RoboLink）、`iConfiguration`（用途和文档地址）及 WebUSB 入口。浏览器控制台通过 Web Serial 访问 USB 串口。

智能体可通过 `robolink-cli` 调用板载 MCP，也可通过 USB CDC（115200）发送一行 `{"jsonrpc":"2.0","id":1,"method":"server/discover"}` 获取操作入口。每条 JSON-RPC 消息以换行结束。

## Examples 例子

- STM32 + CubeMX + CMake：自举硬件中间件-本仓 `firmware/Core/Src/app_main/` 及其 `hal/` 子目录
- STM32 + CubeMX + CMake：`~/Documents/dev/Projects/PlatformIOProjects/STMatrix32`
- ESP32 + PlatformIO：`~/Documents/dev/Projects/PlatformIOProjects/ESPCanvas`
- ESP32 + IDF：小智 `xiaozhi-esp32`（引脚在 `main/boards/<板>/config.h`，选板走 `idf.py menuconfig` 的 `BOARD_TYPE`，没有 tasks.json）

## 许可证

- 代码 [MIT](LICENSE)。
- 文档 [CC BY 4.0](LICENSE-docs)。
- 硬件 [CERN-OHL-P v2](LICENSE-hardware)。
