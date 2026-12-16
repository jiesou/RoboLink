# RoboLink

> 项目参与了[#嘉立创 AI 生态热身赛](https://oshwhub.com/activities/ai-hardware-tool-ecosystem)。

RoboLink 的核心是 `embedded-debug`，一个面向嵌入式板卡上电验证的 Agent Skill。

## [Skills](skills/)

### [`embedded-debug`](skills/embedded-debug/SKILL.md)

智能体根据问题描述、立创 EDA 工程（`.eprj3`）和固件定位故障，通过改代码、烧录、读串口和验证外设调通目标板。

### [`device-vision`](skills/device-vision/SKILL.md)

用 USB 摄像头观察实物表现，检查 LED、屏幕或负载有无变化。

### [`control-device`](skills/control-device/SKILL.md)

通过[硬件中间件](#硬件中间件)给目标板上下电、读写开关量并读取电压和电流。板载 MCP 待实现。

## 硬件中间件

配套板是一块开源 USB 扩展板，带三路继电器输出、一路 MOSFET 低边开关、四路数字输入和一路电压采样。固件已支持 USB CDC 和 INA226 采样。见[原理图和 PCB](hardware/)及[接线说明](.agents/notes/decisions/通道与端子.md)。

## Examples 例子

- STM32 + CubeMX + CMake：自举硬件中间件-本仓 `firmware/Core/Src/app_main/` 及其 `hal/` 子目录
- STM32 + CubeMX + CMake：`~/Documents/dev/Projects/PlatformIOProjects/STMatrix32`
- ESP32 + PlatformIO：`~/Documents/dev/Projects/PlatformIOProjects/ESPCanvas`
- ESP32 + IDF：小智 `xiaozhi-esp32`（引脚在 `main/boards/<板>/config.h`，选板走 `idf.py menuconfig` 的 `BOARD_TYPE`，没有 tasks.json）

## 许可证

- 代码 [MIT](LICENSE)。
- 文档 [CC BY 4.0](LICENSE-docs)。
- 硬件 [CERN-OHL-P v2](LICENSE-hardware)。
