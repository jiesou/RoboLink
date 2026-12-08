---
name: embedded-debug
description: "USE when 需要读串口日志、复位或烧录目标板。"
disable-model-invocation: true
---

# 嵌入式调试

核心思路：后台 `cat` 把串口写进文件，LLM 按需读文件，其余全交给 `openocd`。

## 典型流程

1. 找串口 → 2. 起守护进程 → 3. 复位设备 → 4. 读日志

## 找串口

```bash
ls /dev/ttyUSB* /dev/ttyACM* /dev/serial/by-id/* 2>/dev/null
```

## 起守护进程

```bash
fuser -k /dev/ttyACM0 2>/dev/null; while :; do stty -F /dev/ttyACM0 115200 raw -echo 2>/dev/null && cat /dev/ttyACM0 | while read -r line; do printf '[%s] %s\n' "$(date +%H:%M:%S)" "$line"; done; sleep 1; done >> /tmp/ser.log 2>&1 &
```

## 复位设备（想看启动输出必须做）

**设备复位前，串口通常一片空白。** 起完守护进程后，总要复位一次目标板。

ARM Cortex-M，走 CMSIS-DAP / ST-LINK（OpenOCD SWD 复位）：

```bash
openocd -s /usr/share/openocd/scripts -f interface/cmsis-dap.cfg -f target/stm32f4x.cfg -c "init" -c "reset run" -c "exit"
```

把 `interface/cmsis-dap.cfg` 换成 `interface/stlink-v2.cfg` 等；`target/stm32f4x.cfg` 换成你 MCU 对应的配置。

## 读日志

```bash
tail -50 /tmp/ser.log; : > /tmp/ser.log  # 读完就清空，下次读到的全是新内容
```

## 发命令

```bash
printf 'AT\r\n' > /dev/ttyACM0
```

## 停止

```bash
fuser -k /dev/ttyACM0 2>/dev/null
kill -9 $(lsof -t /tmp/ser.log) 2>/dev/null
```

## 崩溃日志解析

- **ESP32**：`Guru Meditation Error: Core 0 panic'ed` → dump 里的 PC/LR → `xtensa-esp32-elf-addr2line -e build/firmware.elf <地址>`
- **STM32 + CmBacktrace**：寄存器 dump → `addr2line -e build/projectname.elf -a -f <pc> <lr>`
- **裸 Cortex-M**：栈上有异常帧 `r0,r1,r2,r3,r12,lr,pc,xpsr`；读 `0xE000ED28` 处的 SCB CFSR
