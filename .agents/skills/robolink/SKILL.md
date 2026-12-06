---
name: robolink
description: RoboLink 硬件调试链。需要给目标板上下电、开关通道继电器、测电流/电压、读数字输入、做上电→测流→断电的闭环验证时使用。
---

# RoboLink

## 调用方式

```sh
echo '{"jsonrpc":"2.0","id":1,"method":"channel_measure","params":{"channel":0}}' | python3 tools/robolink.py
```

- 一次调用一行请求，stdout 一行 JSON-RPC 2.0 响应（`result` 或 `error{code,message}`），调用必须带 `id` 原样回显（超长 id 截断不可靠）。脚本退出即释放串口，状态全在固件里。普通 RPC 约 30ms 级，`self_test` 约 1–2 秒、`power_cycle` 约 off_ms+0.3 秒，慢是正常的，不要重发。脚本只要打印出这一行，退出码恒为 0——成败看 `error.code`，不要靠 rc 判断（找不到设备、串口忙、打开失败同理都回一行为 -32603）。
- 设备默认自动找 `/dev/serial/by-id/usb-RoboLink_*`；多板固定用环境变量 `ROBOLINK_DEVICE` 指明。
- 人眼冒烟：在 tio 里粘一行同样的 JSON-RPC 请求，固件直接回一行。注意 `power_cycle`/`wait_input`/`self_test` 是脚本组合方法、固件里没有，tio 直发它们回 `-32601`。
- 编号对照（最易开错路，先看这张表）：RPC 的 `channel` 参数是 **1–4，对应板上丝印 CH0–CH3**（如 `channel:2` = CH1）；0=全部 只用于 `channel_status`/`channel_measure`。通道对象回包同时带 `channel`(1-4) 和 `label`("CH0"–"CH3")，上电前靠 `label` 自证没开错路。
- `wait_input` 的 `input` 是 **0–4，对应 X0–X4**（0 基，与 channel 的 1 基不同，别混）；`led_set`/`led_auto` 的 `index` 是 **1–9 语义编号**（1–5=X0–X4，6–9=CH0–CH3；物理左右序仍待板边丝印核对）。

## 工具表

| 工具 | 参数 | 例 |
|---|---|---|
| `robolink_info` | 无 | `{"jsonrpc":"2.0","id":1,"method":"robolink_info"}` |
| `channel_status` | `channel`，0=全部 | `{"jsonrpc":"2.0","id":1,"method":"channel_status","params":{"channel":0}}` |
| `channel_control` | `channel`(1-4，如 `2`=CH1)，`action`=`on`/`off` | `{"jsonrpc":"2.0","id":1,"method":"channel_control","params":{"channel":2,"action":"on"}}` |
| `channel_pulse` | `channel`(1-4)，`duration_ms` 默认500（50–10000）；**异步**：立即返回 `on:true`，到期固件自己关断 | `{"jsonrpc":"2.0","id":1,"method":"channel_pulse","params":{"channel":3,"duration_ms":500}}` |
| `power_cycle` | `channel`(1-4)，`off_ms` 默认1000（0–60000，脚本组合） | `{"jsonrpc":"2.0","id":1,"method":"power_cycle","params":{"channel":4,"off_ms":1000}}` |
| `channel_measure` | `channel`，0=全部 | `{"jsonrpc":"2.0","id":1,"method":"channel_measure","params":{"channel":0}}` |
| `channel_protect` | `channel`(1-4)，`max_current_ma` 必填（>=0，缺参回 -32602 不静默取消），0=取消 | `{"jsonrpc":"2.0","id":1,"method":"channel_protect","params":{"channel":1,"max_current_ma":500}}` |
| `channel_clear_fault` | `channel`(1-4) | `{"jsonrpc":"2.0","id":1,"method":"channel_clear_fault","params":{"channel":1}}` |
| `inputs_read` | 无 | `{"jsonrpc":"2.0","id":1,"method":"inputs_read"}` |
| `wait_input` | `input`(0-4)，`level` 默认true（必须布尔），`timeout_ms` 默认5000（0–600000，脚本组合） | `{"jsonrpc":"2.0","id":1,"method":"wait_input","params":{"input":0,"level":true,"timeout_ms":5000}}` |
| `led_set` | `index`(1-9)，`rgb`=[r,g,b]，每分量 0–255 | `{"jsonrpc":"2.0","id":1,"method":"led_set","params":{"index":6,"rgb":[255,0,0]}}` |
| `led_effect` | `effect`=`solid`/`breathe`/`blink`/`chase`/`rainbow`，`index` 0–9 缺省0=整组，`rgb` 缺省绿（rainbow 忽略 rgb，其余四效果用 rgb），`duration_ms` 缺省10000、合法 0–60000（0=持续到 led_auto），回包带实际 `duration_ms` | `{"jsonrpc":"2.0","id":1,"method":"led_effect","params":{"effect":"chase","index":6,"duration_ms":5000}}` |
| `led_brightness` | `brightness` 必填 0–255，默认 64（别名 `led.brightness`） | `{"jsonrpc":"2.0","id":1,"method":"led_brightness","params":{"brightness":128}}` |
| `led_auto` | `index` 可选，缺省/0=全部恢复语义 | `{"jsonrpc":"2.0","id":1,"method":"led_auto","params":{}}` |
| `beep` | `duration_ms` 默认200，**钳位**到 10–5000 后回包为钳后值（不报错） | `{"jsonrpc":"2.0","id":1,"method":"beep","params":{"duration_ms":200}}` |
| `play_tune` | `name`=`ready`/`tada`/`warn` | `{"jsonrpc":"2.0","id":1,"method":"play_tune","params":{"name":"tada"}}` |
| `self_test` | 无 | `{"jsonrpc":"2.0","id":1,"method":"self_test"}` |
| `device_reboot` | 无 | `{"jsonrpc":"2.0","id":1,"method":"device_reboot"}` |

返回字段：通道对象含 `channel`(1-4)、`label`("CH0"–"CH3" 丝印标签)、`on`、`fault`、`protect_ma`、`bus_mv`、`current_ma`、`power_mw`、`present`（INA226 在线）；`inputs_read` 返回 `x0`–`x3` 电平和 `x4_mv`。`robolink_info` 的 `ina226` 是期望地址十进制数组 `[64,65,66,67]`，是否真在线看 `present[]`。

## 状态语义（易误读，必读）

- `channel_pulse` 异步：回包 `on:true` 且带 `duration_ms`，固件计时到期自动关；回包后立刻测流测的是通电窗口内数值。
- `self_test`：逐路开→测→关，**测后恢复测前开关状态，但跳闸故障路不恢复上电**；结果 `pass`=四路 INA 全在线，`missing` 是缺颗的 `channel` 编号数组，每路行内带 `pass`（`missing` 里的数字是 channel 编号 1–4，对丝印 CHn 要减 1），`base` 是测前形状 `{"channels":[通道对象]}` 的底电流快照，通过播 tada、失败播 warn。`pass:false` 不是 error，rc 仍为 0，看 `missing`/`pass` 字段定性。
- `power_cycle` 保留 `protect_ma`；结束状态恢复测前状态：测前关→结束后关（`final_on:false`），测前开→保持开（`final_on` 按最终实测导出，窗口内跳闸则为 false）。测前关时仍会短暂通电一个测量窗口再关。`before`/`after` 都是单路通道对象，`after` 是通电窗口内测值。注意 `before` 测流本身可能触发保护跳闸锁存。
- `device_reboot` 不保留：重启后四路全关、`protect_ma` 清零，**复位后上电前必须重新 `channel_protect`**。
- `wait_input`：目标电平已满足时立即返回 `matched:true`；超时是正常返回 `{matched:false, inputs:<最后一次值>}`，不是 error。X4(input=4) 以 `x4_mv > 3300` 判高、`<= 3300` 判低，所以电压低且要 `level:false` 时会立即 matched。`inputs_read` 每次调用先刷新采样再回；`channel_status` 的测量字段是最后周期采样（约 100ms 开通道时/1s 全关时刷新），要新鲜值用 `channel_measure`。
- `present:false` = 该路 INA226 没探到（缺颗/地址绑带问题）：`bus_mv/current_ma` 恒 0 不可信，但继电器仍可开关。当前这块板的已知基线：CH2/CH3 的 `present` 为 false（0x42/0x43 无应答，板级绑带问题未修），所以 `self_test` 预期 `pass:false`、`missing:[3,4]`，修板前别信 CH2/CH3 测流。当前接法基线：四路通电时 `bus_mv` 恒 0、`current_ma` 恒 0（COM 跳线未把母线送到输出），所以不带载时测流无信息、保护也不会跳；空闲输入 X0–X3 为 `true`、X4 为 `0mV`。
- `beep`/`play_tune` 都是**立即返回异步播放**：回包快于发声时长（beep 120ms 约 30–60ms 回包），紧接着的操作可能与发声重叠；再发一条曲调会打断前一条。
- `led_effect`：回执只证明固件受理、灯的呈现只能人眼看（无效果回读）。到期自动清除回语义（被覆盖前若有手动色则恢复手动色）；同灯再发效果直接覆盖；故障红闪压住效果（清除故障后未到期效果继续）。
- 输入空闲基线（本板实测）：X0–X3 空闲为 `true`，X4 空闲为 `0mV`；据此可预判 wait_input 应立即命中还是超时。
- 验 `power_cycle` 保持开：先 `channel_control on` 再跑 `power_cycle`，结束应 `final_on:true`；测前关则结束关，不要拿 off 起步当保持开失败。
- `channel_measure` 开着通道却 `bus_mv:0` 时，优先查 COM 跳线档位（在 0V 档/未供电母线就是 0），再怀疑没接负载。

## 错误码

| code | 含义 |
|---|---|
| -32700 | 请求不是合法 JSON（脚本本地或 tio 直发时固件产生，id=null） |
| -32600 | 不是合法 JSON-RPC 2.0 请求（缺 method 或 jsonrpc 不为 "2.0"） |
| -32601 | 方法不存在（固件方法以工具表为准） |
| -32602 | 参数非法（如 channel 不在 1-4、action 不是 on/off、pulse 的 duration_ms 越界、protect 缺 max_current_ma、fault 锁存期 on/pulse） |
| -32603 | 脚本本地失败：找不到设备、串口被占用、等固件应答超时、固件回包不是 JSON |

## device_reboot 后恢复

回包只有 `{"rebooting":true}`，随后 USB 断开重枚举。恢复要在**同一次 shell 调用**里做完（跨工具调用必然漏掉消失窗口、时延不可控），判据是 `uptime_ms` 相对重启前回落（不是绝对"几秒内"，记录重启前的值再比）：

```sh
pre=$(echo '{"jsonrpc":"2.0","id":1,"method":"robolink_info"}' | python3 tools/robolink.py | grep -o '"uptime_ms":[0-9]*' | cut -d: -f2)
echo '{"jsonrpc":"2.0","id":2,"method":"device_reboot"}' | python3 tools/robolink.py
for i in $(seq 50); do lsusb 2>/dev/null | grep -q 0483:5740 || break; sleep 0.2; done
for i in $(seq 50); do lsusb 2>/dev/null | grep -q 0483:5740 && break; sleep 0.2; done
sleep 2
for i in $(seq 20); do out=$(echo '{"jsonrpc":"2.0","id":3,"method":"robolink_info"}' | python3 tools/robolink.py); echo "$out"; echo "$out" | grep -q '"result"' && break; sleep 1; done
post=$(echo "$out" | grep -o '"uptime_ms":[0-9]*' | cut -d: -f2)
echo "uptime before=$pre after=$post"
```

刚枚举时打开串口可能 `Permission denied`，片段里已含 info 重试循环（20 次，约半分钟内必然通；逐次打印便于定位）；消失窗口漏看没关系，以 uptime 回落为准。若循环耗尽仍失败，不要再发 `device_reboot`，等 10 秒后单发一次 `robolink_info`。恢复后四路全关、保护清零、亮度回默认 64，按闭环流程重设保护再上电。

## 回包形状速查

- `channel_status`/`channel_measure`：`channel=1-4` 返回通道对象本身；`channel=0` 返回 `{"channels":[...]}`。
- `channel_control`/`channel_protect`/`channel_clear_fault`：返回单路通道对象复核状态。
- `channel_pulse`：通道对象加 `duration_ms` 字段（异步，见状态语义）。
- `power_cycle`：`{channel, before, after, final_on}`；`self_test`：`{pass, missing, base, channels, final}`，其中 `channels` 是测试窗口内快照（测时 on:true），`final` 是恢复测前状态后的 `{channels:[...]}` 快照；`wait_input`：`{matched, inputs}`。
- `led_set`：`{index, rgb}`；`led_auto`：只回 `{index}`（0=全部恢复语义）；`led_brightness`：`{brightness}`（0=全灭，语义与手动灯共用）。`led_effect`：`{index, effect, duration_ms}`；故障红闪优先于效果，`led_set` 清掉该灯效果，`led_auto` 清效果+手动。`beep`：`{duration_ms}`（钳后值）；`play_tune`：`{tune}`（参数名是 `name`，回包字段是 `tune`）。
- `robolink_info`：`{fw_version, uptime_ms, led_brightness, channel_count, ina226, present, channels}`；当前亮度看此字段，重启后回到默认 64（不持久）。

## 保护跳闸验证（需负载，单 shell 跑）

前置：先确认 COM 跳线已把母线送到输出、且接了已知负载——`channel_measure` 能读到 `bus_mv>0` 才谈得上跳闸（空载电流 0 时限值再小也不会跳）。以 CH1（channel=2）、负载电流约 100mA 为例（限值设 50）：

```sh
# 前置：先测母线。bus_mv=0 说明 COM 未供电到输出，先改跳线/接线，不要继续
echo '{"jsonrpc":"2.0","id":1,"method":"channel_measure","params":{"channel":2}}' | python3 tools/robolink.py
echo '{"jsonrpc":"2.0","id":2,"method":"channel_protect","params":{"channel":2,"max_current_ma":50}}' | python3 tools/robolink.py
echo '{"jsonrpc":"2.0","id":3,"method":"channel_control","params":{"channel":2,"action":"on"}}' | python3 tools/robolink.py; sleep 1
echo '{"jsonrpc":"2.0","id":4,"method":"channel_status","params":{"channel":2}}' | python3 tools/robolink.py
# 有负载过限时期望 fault=true/on=false，下面这发回 -32602；空载不会跳闸、on 仍成功，就回头查母线/负载
echo '{"jsonrpc":"2.0","id":5,"method":"channel_control","params":{"channel":2,"action":"on"}}' | python3 tools/robolink.py
echo '{"jsonrpc":"2.0","id":6,"method":"channel_clear_fault","params":{"channel":2}}' | python3 tools/robolink.py
# 收尾（照抄闭环）
echo '{"jsonrpc":"2.0","id":7,"method":"channel_control","params":{"channel":2,"action":"off"}}' | python3 tools/robolink.py
echo '{"jsonrpc":"2.0","id":8,"method":"channel_protect","params":{"channel":2,"max_current_ma":0}}' | python3 tools/robolink.py
echo '{"jsonrpc":"2.0","id":9,"method":"channel_status","params":{"channel":0}}' | python3 tools/robolink.py
```

## led_effect 回归序列（可直接照跑）

```sh
for e in solid breathe blink chase rainbow; do echo "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"led_effect\",\"params\":{\"effect\":\"$e\",\"duration_ms\":800}}" | python3 tools/robolink.py; sleep 1; done
echo '{"jsonrpc":"2.0","id":1,"method":"led_auto","params":{"index":0}}' | python3 tools/robolink.py
```

## 安全红线

- VIN 档的通道 USB-A 口是高压非标准输出（母线 >6V，OUT 灯紫），勿插标准 USB 设备。
- 先设保护后上电：上电前先 `channel_protect` 设 `max_current_ma`，再 `channel_control on`。过流时固件切断并锁存故障，不会自动恢复。
- 故障锁存必须显式 `channel_clear_fault` 才清除；锁存期间 `channel_control on`/`channel_pulse` 直接回 `-32602` 拒绝上电，先清除再上电。红闪 = 故障，先 `channel_status` 看 `fault` 再处理。
- CH3（channel 4）是低边开关的机器语义里 `on`=给目标板上电：目标板正压由外部端子供给，板上只接通回地通路，不要把 CH3 当继电器干触点用。
- 继电器通道关断时，端子与伴生 USB-A 口同时断电，GND 永久共地。

## 闭环流程

1. `robolink_info` 确认固件与 INA226 在线表。
2. `channel_protect` 按预期负载电流设限值。
3. `channel_control on` 上电 → 等 300ms → `channel_measure` 判负载：有流=绿灯正常、≈0=琥珀（没接负载/没供电/跳线在 0V 档）、母线 >6V=紫灯高压警告。
4. 异常先 `channel_status` 看 `fault`，过流锁存用 `channel_clear_fault` 清除后再复测。
5. 复位验证：`power_cycle` 看断前/断后电流差；整机自检用 `self_test`，看 `missing` 定性失败路。
6. 收尾复核：`channel_status` 一次看清四路 `on`/`fault`/`label`，确认没有遗留通电通道；`device_reboot` 后保护清零，上电前务必重设。
