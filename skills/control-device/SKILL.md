---
name: control-device
description: "USE when 需要读写 RoboLink 板载开关 IO（通道通断、数字输入、电压电流采样）时。"
disable-model-invocation: true
---

# control-device

负责读写开关 IO，是唯一依赖 RoboLink 硬件的 Skill，对应板载 MCP，见 [.agents/notes/decisions/板载MCP.md](../../.agents/notes/decisions/板载MCP.md)。工具表不预先设计，等板载 MCP 落地后再写本文。

RoboLink 硬件中间件没有 Arduino CLI 时，可以用 Linux 脚本 [`firmware/scripts/flash_usb.py`](../../../firmware/scripts/flash_usb.py) 触发 DFU 烧录。
