# 固件引导 skill

本文件是调研稿，只记问题与已知事实，不写方案，不构成项目定义。

## 这个东西是什么

输入一块已经画好的板子，认出主控，把工程建起来、编、烧、跑起来，再逐个外设验一遍。跟“AI 做第一次上电验证”是同一件事的固件侧入口。

## 两条入口对等

- 手里有画好的板子，写第一版固件
- 写完第一版固件，发现硬件要改，回去返工，再回来

主干都是「读图 → 建 → 验」，返工只是多一个回到读图的循环。读图那步要能反复重跑，因为两条路都要用到它。

## 样例工程

| 主控 | 样板 | 位置 |
|---|---|---|
| STM32 | RoboLink | `Core/Src/app_main/` + `app_main/hal/` |
| ESP32 | ElectricMeterDevice | `src/` + `src/hal/` |

两者的形状是同一个：应用目录里放 `main`，`hal/` 里一个外设一对文件，`init` + 周期 `update`，`main` 只负责串流程。ESP 侧是 C++ 味道（`namespace`、`#pragma once`、`constexpr`），STM 侧是 C。

## 用户已经定的

- 唯一真相是立创 CLI 读出的硬件工程；`pins.h` 和 `.ioc` 的 `GPIO_Label` 都是它的投影
- STM 不加额外的 `pins.h`，代码直接用 CubeMX 生成的 label 宏（`CH0_EN_Pin` / `CH0_EN_GPIO_Port`）
- ESP 用 `include/pins.h`，`#define PIN_XXX`
- 烧录的唯一真相是 `.vscode/tasks.json`；脚本只负责执行某个 label，不自己拼命令
- `tasks.json` 由 agent 在目标工程里写，不从 skill 复制
- 不带空壳工程、不钉版本，用各自框架的建工程入口
- CubeMX 的“生成代码”不做成 task，避免和 CMake 的 generate 混淆
- 判据不做工程：agent 不会谎报，会把测试改成永真；要防的是漏项

## 已知事实

- `.vscode/tasks.json` 支持 `dependsOn` + `dependsOrder: sequence`、`options.cwd`、`options.env`、`${workspaceFolder}`、`${env:VAR}`，以及按平台的 `windows:` / `linux:` 覆盖块
- 本仓库的 tasks 命令体是 bash 语法（`if command -v`、`readlink -f`），跨 OS 要靠覆盖块而不是改写命令
- 本仓库 `main.h` 里 label 已生成成宏，说明这条路是通的
- ElectricMeterDevice 的 `pins.h` 带 `ESP32 strapping / UART0` 这类提示注释，是板子特定知识而不是通用知识

## 待查

- 立创 CLI 能读到什么粒度：只有网名，还是能拿到位号、元件属性、功能语义（谁连 I2C、谁是继电器、谁接晶振）
- CubeMX 能不能被程序驱动：有没有无头模式、Linux 版装在哪、生成目录怎么给、退出码语义
- PIO / `idf.py` / `arduino-cli` 各自建工程入口的产物结构，和上面的形状差多少、要挪什么
- 各 OS 上串口命名与硬件访问差异（`COMx` / `/dev/ttyUSB*` / 容器与 WSL）
- 板子不通时能不能从固件现象反查到原理图里的具体网络，这是跨软硬定位的落点

## 一个还没想清的

用户既有软件开发者也有学生。前者要的是“这板子能不能跑”，后者要的是“我画的对不对”。同一套流程的重心可能不同。
