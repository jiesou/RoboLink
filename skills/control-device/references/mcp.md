# 板载 MCP

RoboLink 的 MCP 由板载固件实现，经 USB CDC 暴露为 stdio MCP server。

## 协议

- MCP 2026-07-28，无状态，没有 `initialize` 握手；每个请求自带 `_meta`。
- 只实现 `server/discover`、`tools/list`、`tools/call`；其他方法回 `-32601`。
- 一行一条 JSON-RPC（UTF-8，不含内嵌换行），以换行结束。

## 工具

- `get_channels`：无参数，返回全部输出与输入。
- `get_channel`：`ref` 取 Y0~Y3、X0~X4，返回对应对象。
- `set_channel`：`ref` 和 `on`，只接受 Y0~Y3；返回 `{"ref":"Y2","on":false}`。
- `set_channels`：`outputs` 数组，每项 `{ref, on}`，只接受 Y0~Y3；返回实际写入的项。
- `indicate`：`refs` 数组和 `duration_ms`（默认 3000，上限 30000），让对应通道的指示灯闪蓝光。

## 通道数据

- 输出 Y0~Y3：`ref`、`on`、`mv`、`ma`（INA226）；`overcurrent_warn` 仅告警时出现。
- 输入 X0~X3：`ref`、`is_high`；X4：`ref`、`adc_value`、`mv_reference_only`。
- 对未知 `ref` 或对 X 执行 `set_*` 返回 `isError: true`，不改任何输出。
