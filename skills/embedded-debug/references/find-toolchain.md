# 找工具链

找不到就把候选位置和安装入口报给用户。工具链定进 `.vscode/tasks.json` 之后不再每次重找。

## 从哪几个点找

按这个顺序，命中即停：

1. 工程自己写死的：`.vscode/tasks.json` 设置、脚本里的绝对路径
2. 环境变量：`STM32CubeMX_PATH`、`IDF_PATH`、`IDF_TOOLS_PATH` 这类，
3. 平台包管理器：winget / Chocolatey / Scoop、Homebrew、系统包、Flatpak (STM32CubeMX)
4. 工具官方安装器的默认位置
5. IDE / 编辑器的私有环境：VS Code 扩展自带的 bin、私有插件目录
6. PATH

## 各平台常见落点

- Windows：`Program Files` 与 `Program Files (x86)`、`%LOCALAPPDATA%`、开始菜单快捷方式的目标、注册表 `Uninstall` 项的 `DisplayName`。安装器的默认目录和实际目录经常不同，以快捷方式或 Uninstall 项为准。
- macOS：`/Applications`、`~/Applications`、Homebrew 前缀（Apple Silicon 与 Intel 不同）。`.app` 内的可执行文件名不保证与显示名一致，进包确认一次。
- Linux：发行版包、Flatpak、`.desktop` 的 `Exec=`。

## CubeMX

- Linux：Flatpak 用 `flatpak info com.st.STM32CubeMX` 与 `--show-location`；官方 zip 解压后同时有 `jre/` 和 `stm32cubemx/`

## ESP-IDF

- ESP-IDF：先看 `IDF_TOOLS_PATH` 与 EIM (ESP-IDF Installation Manager) 的安装记录
- VS Code 扩展装的 IDF：扩展有自己的一套 Python 与工具链，跑 `idf.py` 前先确认用的是哪一套。
