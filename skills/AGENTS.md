# skills/

本仓库给 RoboLink 用的 Agent Skill。写的是**给另一个 agent 的操作手册**，不是给人看的项目文档。

## 注意

- 写或改任何 skill 前先读 [Agent Skill 设计要点](../.agents/notes/research/agent-skill-design.md)，按它写。
- 读者已经会写代码，只是不知道坑。通用知识一律不写。只写踩过的：设备名、引脚、工具路径、"必须先复位才出日志"这类反直觉行为。
- 先给跑得通的直线流程，再补分支；不铺垫背景。
- 全文 100 行内。超了就把大块资料挪进 `references/`，正文留一句指向它。
- 中文；命令、寄存器名、报错原文保持原样。
- 不写：原理讲解、设计理由、安全免责声明、脚本源码。
- Skills 需要跨平台 Linux, Windows, MacOS

## frontmatter

```yaml
---
name: embedded-debug
description: "USE when need to read serial logs, reset or flash the target board."
disable-model-invocation: true
---
```

- `description` 常驻上下文，越短越好：一句话干净说明，**只写触发条件**，`USE when` 开头。不列能力清单，不写卖点，不堆英文长句。
- `disable-model-invocation: true` 默认加
