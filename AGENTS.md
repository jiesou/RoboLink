# AGENTS.md

## 仓库目录

- [`skills/`](skills/) 存放 Agent Skills。
- [`firmware/`](firmware/) 存放 STM32CubeMX 工程和烧录工具。
- [`hardware/`](hardware/) 存放立创 EDA 原理图和 PCB。
- [`3d/`](3d/) 存放 SolidCraft 外壳模型。
- [`video/`](video/) 存放影片和可编辑工程。新片开工先读[系列视觉风格](.agents/notes/decisions/视频风格.md)，对照[矩阵屏样片与复现步骤](.agents/notes/research/矩阵屏复现.md)和[参考片](.agents/notes/research/视频参考.md)。

## 开发现状

### Skills

写或改任何 skill 前先读[Agent Skill 设计要点](.agents/notes/research/agent-skill-design.md)，按它写。

`embedded-debug` 的工作流和平台样板见[设计决策](.agents/notes/decisions/embedded-debug.md)。

`device-vision` 的采集入口见 [SKILL.md](skills/device-vision/SKILL.md)。

### 硬件中间件

板卡设计和固件分层见[硬件中间件](.agents/notes/decisions/硬件中间件.md)。

## 待完成

- 按[板载 MCP 设计](.agents/notes/decisions/板载MCP.md)实现板载服务，再补齐 `control-device` 的操作入口。
- 制作 code-video 视频。

## 仓库内工作约定

### 代码与文档

以能演示的原型为目标。代码用惯用名称，只保留必要的接口和变量，让初级程序员能读懂。需要时用中文注释补充关键信息。文档按主题用多级标题组织。

### 固件验证

固件入口在 [`firmware/Core/Src/app_main/`](firmware/Core/Src/app_main/)。构建、烧录和串口以 [VS Code 任务](.vscode/tasks.json)为准，固件改动用实板反馈验证。

### 设计资料

设计决策与过程性研究按[笔记目录约定](.agents/notes/AGENTS.md)查阅。器件资料从[数据手册索引](.agents/notes/research/器件手册.md)进入。
