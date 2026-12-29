#!/usr/bin/env python3
import ctypes
import glob
import os
import struct
import subprocess
import sys
import termios
import time
from pathlib import Path

binary = sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[1] / "build/Release/RoboLink.bin"
libc = ctypes.CDLL("libc.so.6", use_errno=True)
TIOCCLRITTY = 0x5407


def in_dfu():
    return "1eaf:0003" in subprocess.run(["lsusb"], capture_output=True, text=True).stdout


def trigger():
    # 翻 4 次 DTR 后写 1EAF（和官方 upload_reset 一致）；每次之后 TIOCCLRITTY 清掉串口驱动缓存的错误，
    # 否则设备复位后剩下的调用会一直返回 EBADFD，第 4 次落空
    ports = glob.glob("/dev/serial/by-id/usb-RoboLink_*")
    if not ports:
        sys.exit("没有找到 RoboLink CDC")
    fd = os.open(ports[0], os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)

    def ioctl(request):
        arg = ctypes.c_int(termios.TIOCM_DTR)
        return libc.ioctl(ctypes.c_int(fd), ctypes.c_ulong(request), ctypes.byref(arg))

    for _ in range(4):
        ioctl(termios.TIOCMBIC)
        ioctl(termios.TIOCMBIS)
        ioctl(TIOCCLRITTY)
        time.sleep(0.05)
    os.write(fd, b"1EAF")
    os.close(fd)

    start = time.time()
    while time.time() - start < 3:
        if in_dfu():
            return
        time.sleep(0.02)
    sys.exit("DFU 设备没有出现")


def flash():
    result = subprocess.run(
        ["dfu-util", "-d", "1eaf:0003", "-a", "2", "-D", binary],
        capture_output=True,
        text=True,
    )
    print(result.stdout)
    print(result.stderr, file=sys.stderr)
    return "Download done." in result.stdout and "Done!" in result.stdout


trigger()
time.sleep(0.5)  # 等 udev 放开设备节点
for _ in range(5):
    if flash():
        sys.exit(0)
    # 传输中途失败时 bootloader 会一直留在 DFU，直接重试；否则重新敲一次门
    if not in_dfu():
        trigger()
        time.sleep(0.5)
sys.exit(1)
