# 板载MCP

RoboLink 的 MCP 由板载固件用标准 C 直接实现，经 USB CDC 暴露为 stdio MCP server，主机侧不做协议层脚本。

## 协议

- 采用 MCP 2026-07-28，无状态，没有 `initialize` 握手；每个请求自带 `_meta`，服务端不依赖同一连接上的前序请求。
- 只实现 `server/discover`、`tools/list`、`tools/call`；其他请求回 `-32601`。
- stdio 帧格式为一行一条 JSON-RPC 消息（UTF-8，不含内嵌换行）；stdout 只写 MCP 消息，日志走 stderr。
- 固定大小缓冲区，不引入动态内存。

## 传输

主机侧用 socat 做 stdio 与串口的字节桥，不写脚本：

```bash
socat STDIO OPEN:/dev/serial/by-id/usb-RoboLink_*,raw,echo=0,b115200
```

串口按 by-id 产品串定位，不写死 `ttyACM0`。DSH 的 MCP client 会先起临时进程探测 `server/discover`，固件要能承受反复打开和重连。MCP 使用时串口被占用，不同时开 monitor 或 upload。

## 默认状态

固件初始化时把三路 USB 输出（Y0~Y2，CH0~CH2）全部使能；继电器硬件默认断开，初始化时主动吸合。

## 通道数据

`get_channels` 返回：

```json
{
  "outputs": [
    { "ref": "Y0", "on": true, "mv": 5000, "ma": 120 },
    { "ref": "Y1", "on": true, "mv": 5000, "ma": 0 },
    { "ref": "Y2", "on": true, "mv": 5000, "ma": 0, "overcurrent_warn": true },
    { "ref": "Y3", "on": false, "mv": 0, "ma": 0 }
  ],
  "inputs": [
    { "ref": "X0", "is_high": false },
    { "ref": "X1", "is_high": false },
    { "ref": "X2", "is_high": false },
    { "ref": "X3", "is_high": false },
    { "ref": "X4", "adc_value": 1024, "mv_reference_only": 17329 }
  ]
}
```

- X0~X3 是普通 GPIO 数字输入，共用 S/S 极性端；X4 是 PA0 的 ADC（200k/10k 分压），X3 没有 ADC 通道。
- `adc_value` 是 12 位原始值，`mv_reference_only` 按分压比换算，仅作参考，未标定。
- `overcurrent_warn` 只在告警时出现。

## 工具

- `get_channels`：无参数，返回上面的整份状态。
- `get_channel`：传 `ref`（Y0~Y3、X0~X4），返回对应对象。
- `set_channel`：传 `ref` 和 `on`，只接受 Y0~Y3；返回 `{"ref":"Y2","on":false}`。
- `set_channels`：传 `outputs` 数组，每项 `{ref, on}`，只接受 Y0~Y3；返回实际写入的项。
- `indicate`：传 `refs` 和 `duration_ms`（默认 3000，上限 30000），让对应通道的指示灯亮蓝光闪烁，见[灯效.md](灯效.md)。

对未知 `ref` 或对 X 执行 `set_*` 返回工具错误 `isError: true`，不改任何输出。
