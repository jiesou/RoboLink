RoboLink 的 MCP 由板载固件用标准 C 直接实现，经 UART↔stdio 字节桥暴露为 stdio MCP server，主机侧不做协议层脚本，工具表不预先设计。
