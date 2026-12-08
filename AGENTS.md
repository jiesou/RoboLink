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

## 项目

这个项目已经参与 [嘉立创AI生态热身赛](https://oshwhub.com/activities/ai-hardware-tool-ecosystem)，提交文案：

```
RoboLink硬件在环Skill

## 痛点

实现硬件设计，最难的往往是上电验证：从焊好板子到能跑通程序的过程
1. 硬件+原理图+代码聚合少：
  AI适合做跨学科领域的问题定位，但在嘉立创EDA 4.0诞生前，缺乏合适的工具让AI直接读原理图，需要人工提供硬件连接信息
2. 闭环弱：
  AI无法确定板子是否的确跑起来了。但代码能编译，读串口通，负载不一定运作，电机不一定转起来
3. 控制少：
  AI一般可以通过CLI工具来烧录MCU。但板子跑飞，或者烧录需要特殊控制，没法实现硬reset

此前为了让AI调板子，用单独的USB继电器模块（参考 https://github.com/xboot/aidbg），但是它需要手工飞两根线来让AI能通过继电器模块来开关板子的上下电，实在是太麻烦了，而且让桌面变得很乱。

## 项目设计

因而，设想：

让AI可以从用户的问题描述入手，结合
- 嘉立创CLI和.eprj3
- 摄像头视觉输入
- 改代码 -> 烧录 -> 读串口 闭环
来自主推断硬件问题，解决软件问题，直到板子调通

同时最好加入一个硬件中间件，让：
- Agent可以直接开关USB口的输出
- Agent可以读USB口内嵌的电压、电流监测
- Agent可以 输入输出更多开关量

## 预期目标

1. 让不熟悉硬件的软件开发者、学生，轻松上手硬件开发的一个Agent Skill + 一个硬件中间件
2. 多路可开关的USB输出和干接点输出，可得到电压电流。让Agent能够控制现实世界中的硬件
3. 这个硬件中间件本身的固件，也可由专项CLI scripts流程，由Agent闭环烧录。这个中间件本身的硬件设计，也高度由Agent+人协同的开发
```

这是一个灵感源自 https://github.com/xboot/aidbg 的项目

硬件类似于：
- https://oshwhub.com/planevina/multi-function-current-and-volta
- https://oshwhub.com/vrxiaojie/multi-function-high-speed-isolat
- https://oshwhub.com/eda_kwazdnpkc/ch334h_dev
- https://oshwhub.com/ghost119900/voltage-ammeter

Agent-Native的硬件调试Link，同时是Agent-Native的PLC。
Agent通过命令来和板子进行交互，实现Agent in the Loop闭环全自动硬件调试。

本质是一个USB扩展器，但面向极客，让Agent可以：
- 开关继电器
- 对板子上下电
- 看板子在耗多少电
- 摄像头监看（USB上插就行）

可兼作：
- Agent-Native的PLC（不能砍，面向制造业乃至具身智能研发）
- USB转GPIO
- USB扩展器

不做：
- Agent万用表
- Agent可调开关电源
- Agent示波器
- Agent下载器（USB上插就行）
- RS485（USB上插个模块就行）
- 很多通用输入端口（Agent没有手，没有测输入的必要）
- OLED 屏幕（太 Low，弄几个 WS2812 就可以）

做：
- 宽电压与电源拓扑：全板非隔离、全部共地。USB-C VBUS 与 VIN（5~36V 经非隔离 Buck）汇集为 +5V（供 CH334R、继电器线圈与 1117 出 +3V3 给 STM32F103 主控）；通道电压由板载跳线或外部电源在端子侧选通，继电器控制通断，经 25mΩ 采样由 INA226 测流，详见 [.agents/notes/decisions/电源拓扑.md](.agents/notes/decisions/电源拓扑.md)
- USB扩展（CH334R，可接摄像头，也可外接下载器）
  - 4个USB口：3 路对外输出 3 Channel，第 4 路内接 STM32F103 主控
- 核心主控：STM32F103C8T6，12MHz 晶振，引脚分配以 `RoboLink.ioc` 为准
  - 板上引出 SWD 与 UART+NRST 两组排针，接在 CH334R 的 USB 口后面；主控 boot loop 时，Agent 能外接下载器物理复位并重烧
- 电源输入：单USB-C口提供一切供电，也可接线端子外挂宽压 5V~36V DC 供电
- 默认无以太网；如需以太网，主控改用 CH32V307，详见 [.agents/notes/research/以太网方案.md](.agents/notes/research/以太网方案.md)
- 输入：X0~X3 四路数字输入（光耦隔离，共用 S/S 极性端）；X4 一路 0~36V 电压采样（200k/10k 分压 + TVS 钳位，进 PA0 的 ADC）
- 板载人机：多颗级联 WS2812（PB8）、有源蜂鸣器（PB1）、PC13 状态灯
- 原则： **一切皆Channel**
  - CH0~CH2：机械继电器无源干触点（COMx - Yx），对外伴生 USB Type-A 口与 KF128 端子
  - CH3：MOSFET 低边开关，只出端子 Y3，用于对目标板上下电，不伴生 USB 口
  - USB 侧：VBUS 接通道继电器输出节点，与端子 Yx 同节点同通断，GND 永久共地
  - 每通道一颗 INA226（25mΩ 采样）测流测压，共用一条 I2C 与一根 ALERT
  - 通道档位由 H1~H9 跳线把板载 +5V/VIN/0V 选通到 COMx，端子排布详见 [.agents/notes/decisions/通道与端子.md](.agents/notes/decisions/通道与端子.md)

## 做了的

### 硬件设计

可以用 `lceda-pro` CLI 来检查硬件设计

### CMake + CubeMX 固件

主要逻辑： `Core/Src/app_main`
硬件层： `Core/Src/hal`

USB：板载 USB 口跑 CDC 虚拟串口，同一口可触发 DFU 烧录

## 路线图

> 实现后挪到上方，然后从这里删除，不留

- **硬件** 初版
- **软件** 串口命令+Agent直接USB烧录板载核心单片机
- **3D外壳**

## 构建与烧录

开发工具链参见 `.vscode/*` 为唯一真相

板子总是连着，善用工具链做闭环验证

