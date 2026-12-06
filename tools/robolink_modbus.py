#!/usr/bin/env python3
"""RoboLink Modbus TCP 服务（Phase 3）：把板子暴露成 Modbus 从站供 PLC 软件接入。

    pip install "pymodbus>=3.5,<3.7"
    python3 tools/robolink_modbus.py            # 监听 0.0.0.0:502

环境变量：ROBOLINK_DEVICE（串口路径，缺省自动找 by-id）、ROBOLINK_MODBUS_HOST、ROBOLINK_MODBUS_PORT。

寄存器映射（地址为 Modbus 协议地址，pymodbus 数据块内部 0 基）：
  线圈      00001-00004  CH0-CH3 开关（1=通）
  离散输入  10001-10005  X0-X4（X4 以 x4_mv>3300 判高）
  输入寄存器 30001-30012 每通道 3 个（基址 30001+i*3）：
             bus_mv/10、current_ma 原值两补码、power_mw/100
  保持寄存器 40001-40004 每通道保护限值 mA（直写，0=取消）

同一时刻只伺候一种会话：本脚本启动时独占 CDC 串口，退出即释放。
"""
import glob
import importlib.util
import os
import pathlib
import sys
import threading

from pymodbus.datastore import (ModbusSequentialDataBlock, ModbusServerContext,
                                ModbusSlaveContext)
from pymodbus.server import StartTcpServer

_spec = importlib.util.spec_from_file_location(
    "robolink", pathlib.Path(__file__).parent / "robolink.py")
robolink = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(robolink)


class LockedLink:
    def __init__(self, link):
        self._link = link
        self._lock = threading.Lock()

    def call(self, method, params=None, timeout=5.0):
        with self._lock:
            return self._link.call(method, params, timeout)

    def close(self):
        self._link.close()


class CoilsBlock(ModbusSequentialDataBlock):
    def __init__(self, link):
        super().__init__(0, [False] * 4)
        self._link = link

    def getValues(self, address, count=1):
        channels = self._link.call("channel_status", {"channel": 0})["channels"]
        return [bool(channels[address + i]["on"]) for i in range(count)]

    def setValues(self, address, values):
        for i, value in enumerate(values):
            try:
                self._link.call("channel_control",
                                {"channel": address + i + 1,
                                 "action": "on" if value else "off"})
            except robolink.RpcError as error:
                print(f"coil write failed: {error.message}", file=sys.stderr)


class DiscreteInputsBlock(ModbusSequentialDataBlock):
    def __init__(self, link):
        super().__init__(0, [False] * 5)
        self._link = link

    def getValues(self, address, count=1):
        inputs = self._link.call("inputs_read", {})
        values = [inputs.get(f"x{i}", False) for i in range(4)]
        values.append(inputs.get("x4_mv", 0) > 3300)
        return values[address:address + count]


class InputRegistersBlock(ModbusSequentialDataBlock):
    def __init__(self, link):
        super().__init__(0, [0] * 12)
        self._link = link

    def getValues(self, address, count=1):
        channels = self._link.call("channel_measure", {"channel": 0})["channels"]
        registers = []
        for channel in channels:
            registers.append(int(channel["bus_mv"]) // 10)
            registers.append(int(channel["current_ma"]) & 0xFFFF)
            registers.append(int(channel["power_mw"]) // 100)
        return registers[address:address + count]


class HoldingRegistersBlock(ModbusSequentialDataBlock):
    def __init__(self, link):
        super().__init__(0, [0] * 4)
        self._link = link
        self._limits = [0, 0, 0, 0]
        status = link.call("channel_status", {"channel": 0})
        for i, channel in enumerate(status["channels"]):
            self._limits[i] = int(channel.get("protect_ma", 0))

    def getValues(self, address, count=1):
        return self._limits[address:address + count]

    def setValues(self, address, values):
        for i, value in enumerate(values):
            channel = address + i + 1
            self._link.call("channel_protect",
                            {"channel": channel, "max_current_ma": int(value)})
            self._limits[address + i] = int(value)


def resolve_device():
    path = os.environ.get("ROBOLINK_DEVICE")
    if path:
        return path
    ports = sorted(glob.glob("/dev/serial/by-id/usb-RoboLink_*"))
    return ports[0] if ports else None


def main():
    path = resolve_device()
    if not path:
        print("device not found: no RoboLink CDC", file=sys.stderr)
        return 1
    try:
        link = LockedLink(robolink.Link(path))
    except robolink.RpcError as error:
        print(f"cannot open device: {error.message}", file=sys.stderr)
        return 1
    host = os.environ.get("ROBOLINK_MODBUS_HOST", "0.0.0.0")
    port = int(os.environ.get("ROBOLINK_MODBUS_PORT", "502"))
    store = ModbusSlaveContext(
        di=DiscreteInputsBlock(link), co=CoilsBlock(link),
        ir=InputRegistersBlock(link), hr=HoldingRegistersBlock(link))
    store.zero_mode = True  # 数据块按 0 基实现，关掉默认的地址 +1 平移
    context = ModbusServerContext(slaves=store, single=True)
    print(f"RoboLink Modbus TCP listening on {host}:{port}", file=sys.stderr)
    try:
        StartTcpServer(context=context, address=(host, port))
    except KeyboardInterrupt:
        pass
    finally:
        link.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
