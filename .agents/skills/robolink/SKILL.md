---
name: robolink
description: RoboLink 硬件调试链。需要给目标板上下电、开关通道继电器、测电流/电压、读数字输入、做上电→测流→断电的闭环验证时使用。
---

# RoboLink

## 调用方式

```sh
echo '{"jsonrpc":"2.0","id":1,"method":"channel_measure","params":{"channel":0}}' | python3 tools/robolink.py
```

- 一次调用一行请求，stdout 一行 JSON-RPC 2.0 响应（`result` 或 `error{code,message}`），脚本退出即释放串口，状态全在固件里。
- 设备默认自动找 `/dev/serial/by-id/usb-RoboLink_*`；多板固定用环境变量 `ROBOLINK_DEVICE` 指明。
- 人眼冒烟：在 tio 里粘一行同样的 JSON-RPC 请求，固件直接回一行。
- `channel` 编号统一 1–4 对应 CH0–CH3；0=全部 只用于 `channel_status`/`channel_measure`。
- `wait_input` 的 `input` 是 0–4 对应 X0–X4；`led_set`/`led_auto` 的 `index` 是 1–9 语义编号（1–5=X0–X4，6–9=CH0–CH3）。

## 工具表

| 工具 | 参数 | 例 |
|---|---|---|
| `robolink_info` | 无 | `{"jsonrpc":"2.0","id":1,"method":"robolink_info"}` |
| `channel_status` | `channel`，0=全部 | `{"jsonrpc":"2.0","id":1,"method":"channel_status","params":{"channel":0}}` |
| `channel_control` | `channel`(1-4)，`action`=`on`/`off` | `{"jsonrpc":"2.0","id":1,"method":"channel_control","params":{"channel":1,"action":"on"}}` |
| `channel_pulse` | `channel`(1-4)，`duration_ms` 默认500（50–10000） | `{"jsonrpc":"2.0","id":1,"method":"channel_pulse","params":{"channel":3,"duration_ms":500}}` |
| `power_cycle` | `channel`(1-4)，`off_ms` 默认1000 | `{"jsonrpc":"2.0","id":1,"method":"power_cycle","params":{"channel":4,"off_ms":1000}}` |
| `channel_measure` | `channel`，0=全部 | `{"jsonrpc":"2.0","id":1,"method":"channel_measure","params":{"channel":0}}` |
| `channel_protect` | `channel`(1-4)，`max_current_ma`，0=取消 | `{"jsonrpc":"2.0","id":1,"method":"channel_protect","params":{"channel":1,"max_current_ma":500}}` |
| `channel_clear_fault` | `channel`(1-4) | `{"jsonrpc":"2.0","id":1,"method":"channel_clear_fault","params":{"channel":1}}` |
| `inputs_read` | 无 | `{"jsonrpc":"2.0","id":1,"method":"inputs_read"}` |
| `wait_input` | `input`(0-4)，`level` 默认true，`timeout_ms` 默认5000 | `{"jsonrpc":"2.0","id":1,"method":"wait_input","params":{"input":0,"level":true,"timeout_ms":5000}}` |
| `led_set` | `index`(1-9)，`rgb`=[r,g,b] | `{"jsonrpc":"2.0","id":1,"method":"led_set","params":{"index":6,"rgb":[255,0,0]}}` |
| `led_auto` | `index` 可选，缺省/0=全部恢复语义 | `{"jsonrpc":"2.0","id":1,"method":"led_auto","params":{}}` |
| `beep` | `duration_ms` 默认200 | `{"jsonrpc":"2.0","id":1,"method":"beep","params":{"duration_ms":200}}` |
| `play_tune` | `name`=`ready`/`tada`/`warn` | `{"jsonrpc":"2.0","id":1,"method":"play_tune","params":{"name":"tada"}}` |
| `self_test` | 无 | `{"jsonrpc":"2.0","id":1,"method":"self_test"}` |
| `device_reboot` | 无 | `{"jsonrpc":"2.0","id":1,"method":"device_reboot"}` |

返回字段：通道对象含 `channel`(1-4)、`on`、`fault`、`protect_ma`、`bus_mv`、`current_ma`、`power_mw`、`present`（INA226 在线）；`inputs_read` 返回 `x0`–`x3` 电平和 `x4_mv`。

## 安全红线

- VIN 档的通道 USB-A 口是高压非标准输出（母线 >6V，OUT 灯紫），勿插标准 USB 设备。
- 先设保护后上电：上电前先 `channel_protect` 设 `max_current_ma`，再 `channel_control on`。过流时固件切断并锁存故障，不会自动恢复。
- 故障锁存必须显式 `channel_clear_fault` 才清除；红闪 = 故障，先 `channel_status` 看 `fault` 再处理。
- CH3（channel 4）是低边开关的机器语义里 `on`=给目标板上电：目标板正压由外部端子供给，板上只接通回地通路，不要把 CH3 当继电器干触点用。
- 继电器通道关断时，端子与伴生 USB-A 口同时断电，GND 永久共地。

## 闭环流程

1. `robolink_info` 确认固件与 INA226 在线表。
2. `channel_protect` 按预期负载电流设限值。
3. `channel_control on` 上电 → 等 300ms → `channel_measure` 判负载：有流=绿灯正常、≈0=琥珀（没接负载/没供电/跳线在 0V 档）、母线 >6V=紫灯高压警告。
4. 异常先 `channel_status` 看 `fault`，过流锁存用 `channel_clear_fault` 清除后再复测。
5. 复位验证：`power_cycle` 看断前/断后电流差；整机自检用 `self_test`。
