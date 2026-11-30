---
name: grill-with-docs
description: 定制版架构拷问与文档沉淀技能. 仅在新开大系统 (修仙养成, 灵宠, 装备/背包, 离线挂机, 存档) 或核心架构重构时触发; 小迭代, 调 UI, 修明确 Bug 不使用.
---

# grill-with-docs

在启动大系统开发或核心架构重构前, 通过逐支点对齐决策避免返工, 并把最终结论沉淀为仓库长期文档.

## 触发边界

- **触发**: 新开大系统, 跨模块重构, 战斗/数据/存档主框架调整, 或用户显式输入 `/grill-me`.
- **不触发**: 日常小改, 调整单个界面样式, 修复原因明确的局部 Bug.

## 四步执行协议

### 1. 先查再问

开问前先静默读取并掌握现有事实:
- `AGENTS.md` (硬规则, 书写规范, 权限门)
- `Docs/GLOSSARY.md` (领域术语真源)
- 相关 `Docs/Decisions/ADR_*.md`
- `Docs/Architecture/prototype_permissions.yaml` (源码权限现状)
- 目标代码与相关配置表

凡是通过读仓库文件或外部资源包就能确认的事实, 绝不拿来反问用户.

### 2. 决策树逐题拷问

- 使用 `ask_question` 工具每次只问 1 个核心分支问题 (先定根节点, 再定叶子依赖), 并必须为每题给出 `(Recommended)` 推荐方案与简明理由.
- 发现用户表述与 `Docs/GLOSSARY.md` 或现有实现冲突时, 立即点明冲突并请用户拍板.
- 若目标方案将触及 `prototype_permissions.yaml` 中权限为 `NO` 或 `ASK` 的节点, 提前标红提示最小需要解锁的节点清单.

### 3. 克制落盘 (`Docs/` 纯文档)

仅在共识敲定后直接落盘至 `Docs/`, 遵守 `AGENTS.md` ASCII 标点规范, 不贴过程聊天记录:
- 概念边界敲定或新增核心术语 -> 实时更新 `Docs/GLOSSARY.md` (只写概念与边界, 不写实现细节).
- 满足"难逆转 + 缺上下文会困惑 + 做过真实权衡"三条 -> 新增 `Docs/Decisions/ADR_NNNN_<主题>.md` (按现有编号顺延, 标题下三行写记录时间, 读者, 状态).
- 整套设计定稿 -> 写入 `Docs/grill-me/<主题>.md` (包含目标, 减法清单, 架构/时序图, 接口或表结构, 精确权限门清单, 分期实施与验收标准). 协同机制本身的定稿为 `Docs/grill-me/Plan_AntigravityToCodeBuddyDelegation.md`.
- 每次新增或移动 `Docs/` 下文档 -> 同步更新 `Docs/README.md` 索引.

### 4. 单向衔接执行

- 若随后需要写代码, 把定稿方案浓缩成可直接执行的任务说明: 目标, 改动范围, 涉及文件, 权限门清单与验收标准.
- 任务说明经用户确认后, 通过 `Tools/Invoke-CodeBuddy.ps1` 单向派发给 CodeBuddy, 派发即结束本侧流程, 不自动回环 Review. 规则细节见 `.agents/rules/delegate-to-codebuddy.md`.
