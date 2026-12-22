# Agent Skill 设计要点

调研时间：2026-12-18。来源见文末。

## 核心原则

**不是列举命令模板，而是列举方法论：教模型用户想要怎么样，用户希望你怎么做，而不是教模型先执行这个再执行那个**

- 默认模型已经很聪明：只写它不知道的内容，不写通用知识、原理讲解和模板代码。
- 节省上下文：`SKILL.md` 作为目录和方法说明，细节放在一层深的 reference 文件里；脚本直接执行，不读入上下文。
- 区分严格程度：流程和判断标准用文字说明；容易出错、需要一致结果的步骤用脚本完成。
- 复杂任务写成工作流程：列出步骤、检查点、失败后回到哪一步以及验证循环，让模型知道何时停止、何时重试。
- 一条事实只写一次：平台差异放在平台文件，跨平台共性放在正文，外部 CLI 的用法指向对应 skill。
- 先用真实任务找出模型缺什么，再写最小说明；用干净 session 测试，观察模型实际如何阅读和执行。

## 对本仓的做法

- `embedded-debug` 正文只保留：外设调试流程、构建/烧录/串口约定、串口识别、平台资料入口。
- 核对网表是流程中的固定一步，不是新工程专属阶段；网表是引脚依据，代码里的引脚定义需要和它核对。
- 立创 CLI 的网表直接用 `lceda-pro invoke` 在编辑器里读，不落地成中间文件；加载时序和 API 细节写在 SKILL.md，CLI 本身归 `easyeda-cli` skill。
- 平台 references 只写差异和实际遇到的情况，不再使用统一四节结构。

## 来源

- [Skill authoring best practices](https://platform.claude.com/docs/en/agents-and-tools/agent-skills/best-practices)
- [Agent Skills overview](https://platform.claude.com/docs/en/agents-and-tools/agent-skills/overview)
- [Equipping agents for the real world with Agent Skills](https://www.anthropic.com/engineering/equipping-agents-for-the-real-world-with-agent-skills)
- [Skill Design Patterns](https://github.com/agentskillexchange/agent-skills-resources/blob/main/learning/skill-design-patterns.md)
- DSH `dsh-doc` 的 `references/tool-design.md`
