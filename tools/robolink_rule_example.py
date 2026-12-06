#!/usr/bin/env python3
"""最小联锁规则示例：X0 上升沿触发 CH3 脉冲 500ms，循环到 Ctrl-C 退出。

    python3 tools/robolink_rule_example.py

边沿触发：只认 False->True 的跳变，输入一直为高时不会反复触发。
CH3 是低边开关（channel=4）：脉冲期间给目标板上电，目标板正压由外部端子供给。
"""
import glob
import importlib.util
import os
import pathlib
import time

_spec = importlib.util.spec_from_file_location(
    "robolink", pathlib.Path(__file__).parent / "robolink.py")
robolink = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(robolink)


def triggered(previous, current):
    return not previous and bool(current)


def resolve_device():
    path = os.environ.get("ROBOLINK_DEVICE")
    if path:
        return path
    ports = sorted(glob.glob("/dev/serial/by-id/usb-RoboLink_*"))
    return ports[0] if ports else None


def main():
    path = resolve_device()
    if not path:
        print("device not found: no RoboLink CDC")
        return 1
    try:
        link = robolink.Link(path)
    except robolink.RpcError as error:
        print(f"cannot open device: {error.message}")
        return 1
    try:
        previous = bool(link.call("inputs_read", {}).get("x0"))
        print(f"rule armed, x0={previous}", flush=True)
        while True:
            current = bool(link.call("inputs_read", {}).get("x0"))
            if triggered(previous, current):
                link.call("channel_pulse", {"channel": 4, "duration_ms": 500})
                print("x0 rising edge -> CH3 pulse 500ms", flush=True)
            previous = current
            time.sleep(0.05)
    except KeyboardInterrupt:
        pass
    finally:
        link.close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
