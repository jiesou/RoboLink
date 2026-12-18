# CubeMX 与 CubeCLI

## 两套东西

- **STM32CubeMX 自带的 CLI**：与 GUI 同一个 jar（`com.st.mx...maingui.STM32CubeMX`），`-i` 交互、`-s` 带界面跑脚本、`-q` 无界面跑脚本。没有独立的 CLI 二进制。
- **`cube` CLI**：原生 wrapper（Rust，静态链接），随 VS Code STM32 扩展或独立安装，只管 bundle。它不认识经典 CubeMX，经典 CubeMX 也不在它的注册表里。
- `cube mx` 是装了 `stm32cubemx-application` bundle 之后才有的 MX2 前端，与 flatpak 的经典 CubeMX 是两份独立安装。

## 数据库谁管

- 经典 CubeMX 的芯片库在安装目录 `db/`（flatpak 为 `/app/stm32cubemx/db`；Windows 为安装目录 `db\`）。`.ioc` 只写 `Mcu.Name`，工具按名字查 `db/mcu/<name>.xml`，不传路径。
- `.ioc` 记录 `MxCube.Version` 与 `MxDb.Version`；UM1718 写明所需数据库版本不在本机时会自动下载，落在 `~/.stm32cubemx/plugins/updater/loadedSoftware/MX/db`。
- 固件包（HAL）是另一层：`ProjectManager.FirmwarePackage=STM32Cube FW_F1 V1.8.7` 按名字解析到 `~/STM32Cube/Repository/`。
- `cube` 的 bundle 在 `~/.local/share/stm32cube/bundles`，与 CubeMX 的 db 互不共享。

## 新建工程：空基线 vs 板卡模板

- GUI 选 MCU 新建与 CLI `load <mcu>` 是同一套模型：芯片身份 + 应用默认值，**没有**外设、引脚分配、时钟树、SWD、外部晶振、工具链。
- 预填的只有：`File.Version`、`Mcu.CPN` / `Mcu.Name` / `Mcu.Family` / `Mcu.Package`、`MxCube.Version`、`MxDb.Version`，以及 `ProjectManager` 默认项（`CompilerLinker=GCC`、`HeapSize=0x200`、`StackSize=0x400`、`KeepUserCode=true`、`DeletePrevious=true`、`BackupPrevious=false`、`CoupleFile=false`、`MainLocation=Core/Src`、`LibraryCopy=1`、`AskForMigrate=true`、`FreePins=false`、`HalAssertFull=false`、`board=custom` 等）。`ProjectName` / 路径 / 工具链由向导或 `project name|path|toolchain` 给。
- 真正有预填的是板卡模板：`db/plugins/boardmanager/boards/*.ioc`，`loadboard` / GUI 板卡选择直接载入。只覆盖 ST 官方评估板。

## 常见基线要显式写

- 工具链：`ProjectManager.TargetToolchain=CMake`、`ProjectManager.CompilerLinker=GCC`
- SWD：`PA13.Signal=SYS_JTMS-SWDIO`、`PA14.Signal=SYS_JTCK-SWCLK`
- 外部晶振（F103 12 MHz）：`PD0-OSC_IN.Mode=HSE-External-Oscillator`、`PD1-OSC_OUT.Mode=HSE-External-Oscillator`、`RCC.HSE_VALUE=12000000`、`RCC.PLLSourceVirtual=RCC_PLLSOURCE_HSE`，再加 PLL 倍频与 `RCC.SYSCLKSource`
- 引脚位与 IP 清单（`Mcu.Pin*`、`Mcu.IP*`、`Mcu.PinNb`、`Mcu.IPNb`）必须与上面的键一致，漏了加载会失败或忽略。

## 实测记录

2026-12-18，用 flatpak 自带 JRE 直接跑 jar（绕开沙箱里 `flatpak run` 的 bwrap 报错），`HOME=/tmp/agents/mxhome`，`-sj` 脚本 `load STM32F103C8Tx` + `config saveas`：得到 91 行空白 `.ioc`（`/tmp/agents/mxtest/blank.ioc`）。内容就是上面两类：芯片身份 + `ProjectManager` 33 项默认，`TargetToolchain=STM32CubeIDE`、`MainLocation=Src`；另有 `Mcu.IP0..2=NVIC,RCC,SYS`、`Mcu.Pin0=VP_SYS_VS_ND`、`Mcu.Pin1=VP_SYS_VS_Systick`、`NVIC.*` 默认中断表、`PCC.*` 功耗参数、RCC 8 MHz 默认频率、`board=custom`。没有外设、没有用户引脚、没有 HSE。
续跑 `-sj` 脚本加 `set mode SYS "Serial Wire"`、`set pin PA13 SYS_JTMS-SWDIO`、`set pin PA14 SYS_JTCK-SWCLK`、`set pin PA5 GPIO_Output`、`set gpio parameters PA5 GPIO_PuPd GPIO_PULLUP`、`set gpio parameters PA5 GPIO_Label CH0_EN`、`set mode RCC HSE-External-Oscillator` 全部成功，落盘成 `blk.ioc`（109 行）。即经典 CubeMX CLI **能直接配脚、标签、上下拉、模式**，不是只能 `load`。
- 命令带空格（`Serial Wire`）要加引号，否则被改写成 `WireJjSerial Wire`。
- 切过 `project toolchain` 或 `clock set` 后，同一进程里 `load` 会偶发 `BufferedImage.getWidth()` NPE，后续 `project path/toolchain` 连带报 `ProjectSettingsPanel is null`；纯 `load` + `set` 的会话是好的。多步时要么拆成独立进程，要么先不碰 clock/project。
- `project generate noFirmwareDownload` 报 `STM32Cube FW_F1 V1.8.7 is unavailable`：空 `HOME` 下没有 repository，且它会按 CuBeMX 默认去找；用已有 `HOME` 走仓库里已有的 F1 包即可。
- `set mode SYS "Serial Wire"` 只设了模式，生成的 `blk.ioc` 里仍是 `VP_SYS_VS_ND`（No Debug），SWD 引脚要另 `set pin`；`--query` 模式里 `set mode` 会报 `ipsInGroupsAll is null`，`-sj` 脚本模式下才正常。
