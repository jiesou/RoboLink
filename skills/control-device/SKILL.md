---
name: control-device
description: "USE when 需要读写 RoboLink 板载开关 IO（通道通断、数字输入、电压电流采样）时。"
disable-model-invocation: true
---

# control-device

开关 IO 走板载 MCP，主机侧只有这一个 CLI（`mcporter` + `socat`），工具表见 [板载MCP.md](../../.agents/notes/decisions/板载MCP.md)。

```sh
C=skills/control-device/scripts/robolink-cli
$C list robolink --schema          # 看当前工具表
$C call robolink.get_channels
$C call robolink.get_channel ref=Y1
$C call robolink.set_channel ref=Y1 on=true
$C call robolink.set_channels outputs='[{"ref":"Y1","on":false}]'
$C call robolink.indicate refs='["Y0","X2"]' duration_ms=1000

skills/control-device/scripts/robolink-web       # http://localhost:8787 看板子状态，点 Y 块可开关
skills/control-device/scripts/robolink-flow 200  # Y0~Y3 流水切换，200ms 一步
```

- 每次调用自己起一个 `socat` 连 `usb-RoboLink_*` 的 by-id，跑完就退，串口不常驻占用；配置写在 `~/.local/state/robolink-cli/mcporter.json`，`imports: []` 只留 robolink。
- 工具错误（未知 `ref`、对 X 执行 `set_*`）打印消息并以退出码 1 结束。
- 数组/对象参数用单引号包 JSON。
- 输出默认全断；`mv`/`ma` 是 INA226 读数，通道没供电就是 0。
- `robolink-web` 是独立的状态面板，靠 `get_channels` 每 300ms 刷新；端口用 `ROBOLINK_WEB_PORT` 改。
- `robolink-flow` 是 Y0~Y3 流水切换（一条常驻连接，约 200ms 一步），Ctrl-C 退出并把 Y0~Y3 全断。
- `robolink-web` / `robolink-flow` 运行时占着串口，和 `$C call`、monitor、烧录不要同时开。
- 如果某次调用卡住超过 30s：确认板子还在（`ls /dev/serial/by-id/`），并 `$C daemon stop` 一下再试。

没有 Arduino CLI 时，可以用 [`firmware/scripts/flash_usb.py`](../../firmware/scripts/flash_usb.py) 触发 DFU 烧录。
