# AGENTS.md

> AGENTS.md 只定义项目当下状态，即 **做什么**，不放细节实现和过程性研究
> 细节实现和过程性研究，规划参考当前存储库的 `./.agents/notes/AGENTS.md`
> 芯片数据手册链接见 `./.agents/notes/research/器件手册.md`

## 开发原则

- 我们要的是精简，易读可维护原型，不是工业化项目，我们要的是“它能跑起来演示”，而不是“能落地”
  - 想象一个初级程序员， **不看注释** 能不能轻松读懂代码。将这个设为标准
  - **高内聚** 不需要暴露的不暴露，不需要的变量不创建
  - 不要堆砌文档和注释！让代码自己说话
  - 不要造名词——observers、conns、live 这种稀奇古怪的名词只会让人读不懂
- 注释用中文，只补充有助于理解的内容
- 直接列清内容，少堆表格；对比项确实多时才用表

## 项目

这个项目已经参与 [嘉立创AI生态热身赛](https://oshwhub.com/activities/ai-hardware-tool-ecosystem)

- [.agents/notes/decisions/参赛文案.md](.agents/notes/decisions/参赛文案.md)
- [.agents/notes/decisions/项目定位.md](.agents/notes/decisions/项目定位.md)

项目的核心是 `embedded-debug` Skill。


## 做了的

### Skills

#### embedded-debug

见 [.agents/notes/decisions/embedded-debug.md](.agents/notes/decisions/embedded-debug.md)

#### device-vision

#### control-device

负责读写开关 IO 的 skill，是唯一依赖 RoboLink 硬件的那个，对应板载 MCP；Agent 通过它可以直接开关 USB 口的输出，读 USB 口内嵌的电压、电流监测，输入输出更多开关量。

见 [.agents/notes/decisions/板载MCP.md](.agents/notes/decisions/板载MCP.md)

### 硬件中间件

见 [.agents/notes/decisions/硬件中间件.md](.agents/notes/decisions/硬件中间件.md)

## 路线图

> 实现后挪到上方，然后从这里删除，不留

- code-video 视频

## 构建与烧录

开发工具链参见 `.vscode/*` 为唯一真相

板子总是连着，善用工具链做闭环验证
