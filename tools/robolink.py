#!/usr/bin/env python3
import fcntl
import glob
import json
import os
import select
import sys
import termios
import time
import tty


def dumps(obj):
    return json.dumps(obj, separators=(",", ":"))


def print_error(request_id, code, message):
    print(dumps({"jsonrpc": "2.0", "id": request_id,
                 "error": {"code": code, "message": message}}))


class RpcError(Exception):
    def __init__(self, code, message):
        super().__init__(message)
        self.code = code
        self.message = message


class Link:
    def __init__(self, path):
        try:
            self.fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        except OSError as error:
            raise RpcError(-32603, f"cannot open device: {error.strerror or error}")
        try:
            fcntl.flock(self.fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError:
            os.close(self.fd)
            raise RpcError(-32603, "device busy")
        tty.setraw(self.fd)
        attrs = termios.tcgetattr(self.fd)
        attrs[4] = attrs[5] = termios.B115200
        termios.tcsetattr(self.fd, termios.TCSANOW, attrs)
        self.buffer = bytearray()
        self.next_id = 0

    def close(self):
        os.close(self.fd)

    def call(self, method, params=None, timeout=5.0):
        self.next_id += 1
        request = {"jsonrpc": "2.0", "id": self.next_id, "method": method}
        if params is not None:
            request["params"] = params
        line = dumps(request).encode() + b"\n"
        os.write(self.fd, line)
        response = self.read_line(timeout)
        try:
            parsed = json.loads(response)
        except ValueError:
            raise RpcError(-32603, "invalid response from device")
        if "error" in parsed:
            error = parsed["error"]
            raise RpcError(error.get("code", -32603), error.get("message", "device error"))
        return parsed.get("result")

    def read_line(self, timeout):
        deadline = time.time() + timeout
        while time.time() < deadline:
            newline = self.buffer.find(b"\n")
            if newline >= 0:
                line = bytes(self.buffer[:newline + 1])
                del self.buffer[:newline + 1]
                return line.strip()
            ready, _, _ = select.select([self.fd], [], [], 0.2)
            if ready:
                try:
                    chunk = os.read(self.fd, 4096)
                except BlockingIOError:
                    continue
                if chunk:
                    self.buffer += chunk
        raise RpcError(-32603, "timeout waiting for response")


def power_cycle(link, params):
    channel = params.get("channel")
    if type(channel) is not int or channel < 1 or channel > 4:
        raise RpcError(-32602, "invalid params: channel")
    off_ms = params.get("off_ms", 1000)
    if type(off_ms) is not int or off_ms < 0 or off_ms > 60000:
        raise RpcError(-32602, "invalid params: off_ms")
    before = link.call("channel_measure", {"channel": channel})
    was_on = bool(before.get("on"))
    try:
        link.call("channel_control", {"channel": channel, "action": "off"})
        time.sleep(off_ms / 1000)
        link.call("channel_control", {"channel": channel, "action": "on"})
        time.sleep(0.3)
        after = link.call("channel_measure", {"channel": channel})
    except Exception:
        try:
            link.call("channel_control", {"channel": channel,
                                          "action": "on" if was_on else "off"})
        except Exception:
            pass
        raise
    if not was_on:
        link.call("channel_control", {"channel": channel, "action": "off"})
        final_on = False
    else:
        final_on = bool(after.get("on"))
    return {"channel": channel, "before": before, "after": after, "final_on": final_on}


def wait_input(link, params):
    index = params.get("input")
    if type(index) is not int or index < 0 or index > 4:
        raise RpcError(-32602, "invalid params: input")
    level = params.get("level", True)
    if type(level) is not bool:
        raise RpcError(-32602, "invalid params: level")
    timeout_ms = params.get("timeout_ms", 5000)
    if type(timeout_ms) is not int or timeout_ms < 0 or timeout_ms > 600000:
        raise RpcError(-32602, "invalid params: timeout_ms")
    deadline = time.time() + timeout_ms / 1000
    inputs = None
    matched = False
    while True:
        inputs = link.call("inputs_read", {})
        if index < 4:
            value = inputs.get(f"x{index}")
        else:
            value = inputs.get("x4_mv", 0) > 3300
        if value == level:
            matched = True
            break
        if time.time() >= deadline:
            break
        time.sleep(0.05)
    return {"matched": matched, "inputs": inputs}


def self_test(link, params):
    status = link.call("channel_status", {"channel": 0})
    was_on = [item.get("on", False) for item in status.get("channels", [])]
    base = link.call("channel_measure", {"channel": 0})
    rows = []
    missing = []
    try:
        for channel in (1, 2, 3, 4):
            link.call("channel_control", {"channel": channel, "action": "on"})
            time.sleep(0.2)
            row = link.call("channel_measure", {"channel": channel})
            link.call("channel_control", {"channel": channel, "action": "off"})
            time.sleep(0.1)
            row = {**row, "pass": bool(row.get("present"))}
            if not row["pass"]:
                missing.append(channel)
            rows.append(row)
    except Exception:
        for index, on in enumerate(was_on):
            try:
                link.call("channel_control", {"channel": index + 1,
                                              "action": "on" if on else "off"})
            except Exception:
                pass
        raise
    base_channels = base.get("channels", [])
    for index, on in enumerate(was_on):
        faulted = (index < len(base_channels) and base_channels[index].get("fault")) \
            or (index < len(rows) and rows[index].get("fault"))
        if on and not faulted:
            link.call("channel_control", {"channel": index + 1, "action": "on"})
    passed = not missing
    link.call("play_tune", {"name": "tada" if passed else "warn"}, timeout=2.0)
    final = link.call("channel_status", {"channel": 0})
    return {"pass": passed, "missing": missing, "base": base, "channels": rows, "final": final}


def resolve_device():
    path = os.environ.get("ROBOLINK_DEVICE")
    if path:
        return path
    ports = sorted(glob.glob("/dev/serial/by-id/usb-RoboLink_*"))
    return ports[0] if ports else None


def main():
    raw = sys.stdin.readline()
    try:
        request = json.loads(raw)
        if not isinstance(request, dict):
            raise ValueError
    except ValueError:
        print_error(None, -32700, "parse error")
        return
    request_id = request.get("id")
    method = request.get("method")
    params = request.get("params") or {}
    if not isinstance(method, str) or not isinstance(params, dict):
        print_error(request_id, -32600, "invalid request")
        return

    composites = {"power_cycle": power_cycle, "wait_input": wait_input,
                  "self_test": self_test}
    if method in composites and request.get("jsonrpc") != "2.0":
        print_error(request_id, -32600, "invalid request")
        return
    path = resolve_device()
    if not path:
        print_error(request_id, -32603, "device not found")
        return

    link = None
    try:
        link = Link(path)
        if method in composites:
            result = composites[method](link, params)
            print(dumps({"jsonrpc": "2.0", "id": request_id, "result": result}))
        else:
            # 透传原始请求，固件响应原样打印
            os.write(link.fd, (dumps(request) + "\n").encode())
            print(link.read_line(5.0).decode(errors="replace"))
    except RpcError as error:
        print_error(request_id, error.code, error.message)
    finally:
        if link is not None:
            link.close()


if __name__ == "__main__":
    main()
