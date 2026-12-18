# code-video 先行方案

## 结论

先发视频再优化 Skill，成立，先做 EP0。

- Skill 的卖点是闭环实证（改代码→烧录→读串口→验外设），闭门自评改一百行不如一支真实视频：观众看到哪卡住，Skill 就往哪补。
- 「做好再发」的问题是列单依赖硬件齐套，三个老 Example 的板现在并不都在桌上，等齐了黄花菜凉了，参赛窗口也过了。
- 视频同时是优化的考卷：每期用干净 session 走一遍 skill（`HOME=/tmp/agents/skill-home dsh headless --approval-policy never "<任务>"`），卡点即 skill 的漏，补完重跑，直到新 session 一遍过（见 decisions/embedded-debug.md）。

### 比赛逻辑（活动页实查，2026-12-16）

- 报名立项与作品提交窗口：2026-12-03 至 2027-02-12，现在约剩 8 周。
- 提交硬要求：GitHub 公开仓库要有真实连续的开发记录（不得临期一次性上传）；README 中含验收表；仓库须包含至少 3 个可运行的测试案例，并写明运行命令与预期结果。
- 演示视频须真实输入、操作过程、可核验结果，并演示条件变化或异常处理；README 与视频发布话题/简介必须完整保留 `#嘉立创EDA AI生态热身赛`。
- 评审含社区影响力：系列视频早发、持续发，直接攒社区影响力分。

### EP0 范围裁决（已定）

- EP0 只用 RoboLink 自举，不等另三块板：它是现在唯一在线的板，能立刻真跑完整闭环（CubeMX/CMake+自家 DFU 远程烧录），首发不被老项目的半天复活成本阻塞。
- STMatrix32 做 EP1：实物可找，约半天让它跑起来。它和 EP0 同芯片不同工具链（CubeMX/CMake vs PlatformIO），对照正好讲 skill 的核心主张「跟着工程现有工具链走」；同时补齐 ≥3 个可运行案例的关键路径，须在 2027-02-12 前跑通并写进 README。
- 顺序逻辑：自举真跑（EP0）→ 独立 STM32 工具链对照（EP1 STMatrix32）→ ESP32 矩阵全家桶（EP2 ESPCanvas）→ IDF 收尾（EP3 小智）。证据强度逐期递增。
- EP0 补拍只拍第 1 条（RoboLink WS2812），用户自行手机横屏拍后插播；没拍到 EP0 也能纯屏幕发出。
- README 中 STMatrix32 归类暂不改（用户定）；提交前必须改对，视频口播按实况讲 PlatformIO。

## 现状盘点（2026-12-16 本机实查）

### RoboLink 自举（STM32+CubeMX+CMake）

- 本仓 `firmware/Core/Src/app_main/`：WS2812 彩虹、INA226 每秒串口打印、`hello` 命令回 `Hello World`。
- 板是现在唯一插着的：`/dev/serial/by-id/usb-RoboLink_RoboLink_6D7B37705766`。
- `.vscode/tasks.json` 已有 build/upload/monitor；`firmware/build/Release/RoboLink.bin` 在。
- 缺口：仓库根目录 `scripts/build.py`、`upload.py` 还没按 skill 规矩拷过去（EP0 开拍前补上，正好是 skill 的第一课）。
- 烧录路径：CDC DTR 翻 4 次+写 `1EAF` 触发 maple DFU（见 decisions/USB烧录与CDC.md），理论上可远程重烧，待 EP0 实测；失败就如实拍「进 bootloader 那一下还要人」，不假装全自动。

### STMatrix32（实际 PlatformIO，非 CubeMX）

- 实况：PlatformIO+Arduino，bluepill F103C8，双 env（cmsis-dap / serial），`main.cpp`+`RGBMatrix` 共 373 行，没有 tasks.json。
- README 草稿把它写成 CubeMX+CMake 是误记，开拍前改对归类即可，不动工程。
- 硬件：BluePill+RGB 矩阵，现在没插 DAP、没上电；成品动画镜头倒推可用。
- 实物可找回，约半天可让它重新跑起来（老项目，预期含依赖老化、接线核对、DAP 或串口 bootloader 路径确认）。

### ESPCanvas（ESP32+PlatformIO）

- 1384 行，11 个外设文件（buttons/buzzer/canvas/espnow_sync/joystick/matrix/rainbow/touch 等），`.pio` 构建产物在，没有 tasks.json，引脚没有集中 `pins.h`（散在各外设文件，skill 的 platformio.md 已提醒「首次照它落新工程先读现有接口形状」）。
- 硬件：ESP32dev+Hub75 矩阵全家桶最重，现在没插；成品画面（矩阵点亮、触摸画板）效果最强，适合做系列的封面级镜头。

### 小智 xiaozhi-esp32（ESP32+IDF）

- 上游完整克隆，`sdkconfig` 已选 `BOARD_TYPE_BREAD_COMPACT_WIFI`，没有 tasks.json——这正是 skill 已写明的：IDF 扩展桩不能盲跑，脚本见 `${input:` 退 2，或直接跑 `idf.py` 原命令。
- 硬件：手头具体是哪块板需用户确认（面包板 compact wifi 还是别的板），且涉及配网/服务器，拍摄成本最高，放系列后段。

### 共通判断

- 三个老 Example 的写法不合预期模板（没有统一 `xxx_init()+xxx_update()` 接口形状、各行其是），这是老项目的原貌，不改、不洗。视频本来就不展示写法，代码画面只露入口骨架（tasks 三 label、main 只串流程的那几行、build/upload 命令）。
- 三个 Example 的价值是工具链覆盖样本（PIO/STM32、PIO/ESP32、IDF/ESP32）+ 成品素材库，不是规范样板。用它们验的是 skill 的跨工程入口，不是工程质量。
- 现在桌上只有 RoboLink 一块板在线，其余三块均未枚举到 USB（无 ESP32 串口、无 DAP）。

## EP0 分镜（约 3 分钟，纯屏幕即可发，补拍镜头为增益）

- 0:00 标题「让 AI 自己烧板子、看串口、验外设——RoboLink」
- 0:10 痛点：代码能编译 ≠ 板子跑起来了（负载动不动、灯亮不亮，编译说不了）
- 0:35 Skill 本体：64 行正文 + 3 份平台 references + 2 个脚本 + `.vscode/tasks.json` 三个 label（build/upload/monitor）。只记踩过的坑，不铺原理。
- 1:00 真实闭环（RoboLink 自举，全部本机实测，不造假）：改一处（打印间隔/灯速）→ `scripts/build.py` → `scripts/upload.py` 走 DFU → 先起 monitor 再复位 → 串口出 `Hello World` + INA226 采样流；WS2812 变化用补拍镜头插播。
- 异常演示（比赛视频要求）：先起 monitor 再复位的顺序反了就一片空白，复位后才出启动行——这条正好是 skill 里最值钱的坑，片中实证一次。
- 2:10 诚实边界：`control-device` 板载 MCP 还没实现；三个 Example 硬件未齐，这期只验最齐的一个，另三期倒推+真跑补上。
- 2:40 路线预告：STMatrix32（STM32·PIO）→ ESPCanvas（ESP32·PIO）→ 小智（ESP32·IDF），评论区点名下期顺序。
- 片尾：仓库链接 + 参赛活动链接。

## 系列排布与倒推法

- EP0 RoboLink 自举：唯一能真跑纯屏幕闭环的，先发。
- EP1 STMatrix32 真跑：半天复活实物后真跑，RGB 矩阵动画 + PIO 双 env 对照；同芯片两种工具链的对照期。
- EP2 ESPCanvas 倒推：成品镜头（矩阵/触摸/彩虹）+ skill 入口对照，片中明示「成品倒推」，不冒充真跑。
- EP3 小智：等板型与配网确认后做，能真跑则真跑。
- 每期结尾固定回写动作：干净 session 实测卡点 → 补 skill 对应 reference → 下期开头报「上期卡在哪、改了什么」，形成连续剧的钩子。

## 硬件补拍清单（用户手机横屏直拍，每条约 10 秒，原文件给即可）

- RoboLink 板全景+WS2812 彩虹近景（EP0 增益，非必需）
- ESPCanvas 矩阵点亮+触摸划一笔（EP1 主镜头）
- STMatrix32 RGB 矩阵动画（EP2 主镜头）
- 小智开机对答（EP3 前再定）
- 顺光拍、关滤镜美颜；矩阵画面注意刷新条纹（拉远一点、灯别太暗）。

## Skill 优化路线（视频驱动，不闭门优化）

- P0 随 EP0：根目录拷 `scripts/` 并实测 DFU upload；README 改对 STMatrix32 归类。
- P1 每期一补：给对应 Example 工程补 `.vscode/tasks.json` 三 label（最小改动，不规范化老代码），卡住处回写 reference。
- P2 有观众反馈后再排：板载 MCP / `control-device` 操作入口（最重，依赖硬件中间件板实物）。
- P2 一等公民 Linux 桌面先实测：立创工程 → CubeMX 建工程与生成 CMake。经典 `.ioc` 用 `flatpak run com.st.STM32CubeMX -q`，`load` / `loadboard` / `config load` + `config saveext` + `project generate` 只建骨架，配脚由 AI 按网表写进 `.ioc`。数据库全在装好的 CubeMX 里（`db/mcu/*.xml`、`db/mcu/IP/*.xml`、`db/plugins/boardmanager/boards/*.ioc`），skill 不存模板文件。MX2 只覆盖 C5/G5/H7P，F103 不适用；换新系列时才看 `cube mx project create-from-mcu` + `pinout` + `generate --format cmake`。
- P2 回检：网表导出走 `lceda-pro doc api --search netlist` 查到的 `SCH_ManufactureData.getNetlistFile` / `SCH_Netlist.getNetlist`，与 `.ioc`、生成宏按引脚 join 出差分（多/少/名字不符/上下拉冲突）。`.eprj3` 已在 git，不另存网表快照；实测前不写进 skill 正文。
- Windows/macOS 等拿到机器再验：`cube` 是原生 wrapper，`stm32cubemx-application` 覆盖 x86_64-windows / x86_64-darwin / aarch64-darwin；经典 CubeMX zip 自带 jre。未实测不算数。

## 制作与发布流程

### 制作

- 采集真实证据：build 日志、upload 结果、串口原始日志，失败也留痕。
- 成片方式二选一（开工时试听后定）：ffmpeg/PIL 逐帧生成终端风画面+字幕，或真实屏幕录制加旁白。B 站横屏 16:9、1080p。
- 无真人声时字幕版照发（静音轨），音乐只用平台曲库，避免版权问题。

### B 站稿要素

- 标题备选：「让 AI 自己烧录、看串口、验外设｜RoboLink embedded-debug EP0」
- 简介须完整保留话题 `#嘉立创EDA AI生态热身赛`；内容含痛点一句、仓库链接、参赛活动链接、三期预告、验证方式说明（EP0 真跑、后续期真跑/倒推逐期明示）。
- 分区科技区，分区标签：嵌入式、Agent Skill、STM32、ESP32、开源硬件。
- 置顶评论：自答「硬件不齐怎么办」+ 下期点名。

### 发布门

- 成片和文案先给用户过目，公开内容发布前再确认一次（仓库规矩，两次确认不递减）。
- 发布后评论里的问题进 skill 优化清单，不在评论区现场编答案。

## 风险与降级

- DFU 远程烧录实测失败：片中如实呈现手动进 bootloader 的那一下，标题文案都不写「全自动」。
- 三块板一时找不齐：系列改倒推片，每期开头明示验证方式（真跑/倒推），不混淆。
- 时间盒：EP0 采集+成片半天内完成，超时先发字幕版，后续期次再补配音。
- TTS 中文音质不行就不用，字幕版可直接发。

## 已确认项

- EP0 只用 RoboLink 自举先发，不等另三块板；STMatrix32 实物找回、约半天复活后做 EP1。
- 补拍只拍 RoboLink WS2812 一条，其余期次再定。
- README 的 STMatrix32 归类暂不改；2027-02-12 提交前改对（PlatformIO）。
