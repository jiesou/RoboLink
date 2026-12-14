#!/usr/bin/env python3
import argparse
import subprocess
import sys
import tempfile
import time
from pathlib import Path

INPUT_FORMAT = {"linux": "v4l2", "darwin": "avfoundation", "win32": "dshow"}
LIST_INPUT = {"darwin": "", "win32": "dummy"}
WARMUP = 2


def devices():
    if sys.platform != "linux":
        return []
    return [(f"/dev/{node.name}", (node / "name").read_text().strip()) for node in sorted(Path("/sys/class/video4linux").glob("video*"))]


def works(path):
    # 只问设备有没有采集能力，不启动取流，摄像头指示灯不会亮
    import fcntl
    import os
    import struct

    try:
        fd = os.open(path, os.O_RDWR)
    except OSError:
        return False
    try:
        capability = bytearray(104)
        fcntl.ioctl(fd, 0x80685600, capability)
    finally:
        os.close(fd)
    # struct v4l2_capability: driver[16] card[32] bus_info[32] version capabilities device_caps reserved[3]
    capabilities, device_caps = struct.unpack_from("<II", capability, 84)
    return bool((device_caps or capabilities) & 1)


def list_devices(fmt):
    if sys.platform == "linux":
        for path, name in devices():
            print(f"{path}  {name}  {'可用' if works(path) else '不可用'}")
    else:
        subprocess.run(["ffmpeg", "-hide_banner", "-f", fmt, "-list_devices", "true", "-i", LIST_INPUT[sys.platform]])
    return 0


def pick_device():
    if sys.platform != "linux":
        sys.exit("这个平台不能自动挑设备：先运行 --list，再把里面的设备名原样传给 --device")
    for path, name in devices():
        if works(path):
            return path
    sys.exit("没有可用的摄像头；运行 --list 看看有哪些设备")


def main():
    fmt = INPUT_FORMAT.get(sys.platform)
    if fmt is None:
        sys.exit(f"unsupported platform: {sys.platform}")

    parser = argparse.ArgumentParser(description="抓 USB 摄像头画面，存成 JPEG", formatter_class=argparse.ArgumentDefaultsHelpFormatter)
    parser.add_argument("--device", default="auto", help="摄像头设备。Linux: /dev/video2；Windows: video=HD Camera；macOS: 0 或设备名。auto 只在 Linux 可用")
    parser.add_argument("--fps", type=float, help="连拍时每秒抓几张")
    parser.add_argument("--seconds", type=float, help="连拍多少秒；必须与 --fps 一起给")
    parser.add_argument("--out-dir", help="输出目录；不给就用系统临时目录")
    parser.add_argument("--crop", help="只保留画面的一块，格式 w:h:x:y，例 400:300:440:200")
    parser.add_argument("--list", action="store_true", help="列出摄像头设备并标出哪些可用，然后退出")
    args = parser.parse_args()

    if args.list:
        return list_devices(fmt)
    if bool(args.fps) != bool(args.seconds):
        parser.error("连拍要同时给 --fps 和 --seconds；都不给就是抓一张")

    device = pick_device() if args.device == "auto" else args.device
    out = Path(args.out_dir) if args.out_dir else Path(tempfile.gettempdir()) / "robolink-vision" / time.strftime("%Y%m%d-%H%M%S")
    out.mkdir(parents=True, exist_ok=True)
    burst = bool(args.fps)

    filters = [f"fps={args.fps}"] if burst else []
    filters.append(f"trim=start={WARMUP}")
    if burst:
        filters.append("setpts=PTS-STARTPTS")
    if args.crop:
        filters.append(f"crop={args.crop}")

    if burst:
        target = str(out / "frame_%03d.jpg")
        limit = ["-vf", ",".join(filters), "-t", str(args.seconds)]
    else:
        target = str(out / "frame.jpg")
        limit = ["-vf", ",".join(filters), "-frames:v", "1"]

    print(f"正在抓帧：{device}（已丢弃开头 {WARMUP} 秒，相机自动曝光还没收敛）", file=sys.stderr)
    command = ["ffmpeg", "-v", "error", "-y", "-f", fmt, "-i", device, *limit, "-q:v", "3", target]
    if subprocess.run(command).returncode != 0:
        print("抓帧失败；用 --list 看哪些设备可用", file=sys.stderr)
        return 1

    for path in sorted(out.glob("*.jpg")):
        print(path)
    return 0


if __name__ == "__main__":
    sys.exit(main())
