# ADR 0003: AI 过程产物不入库

> 记录时间: 2026-11-27. 读者: 人 + AI. 状态: 已定.

## 背景

仓库里 43 篇 md 加 1 篇 txt 中, 有 38 篇是 AI 的过程产物, 分布在三个层级:

- `.codebuddy/plans/`: 1 篇 (仓库根) 加 6 篇 (工程根) 加 17 篇 (源码根). 同一工具出现三份目录, 原因是 IDE 曾在不同层级打开过工作区.
- `.workbuddy/memory/`: 11 篇会话记忆; `.workbuddy/audit/`: 3 篇 md 加 1 篇 txt 审计报告. 属已停用的旧工具 WorkBuddy.

后果: 无法判断一篇文档是"必须遵守的规则"还是"某次会话的临时分析"; 计划文档零散堆积且互相矛盾时无人回收; 每次 clone 都被无用历史污染.

## 决策

AI 过程产物一律不入库. 迁移时将历史过程产物整目录移动到本机归档目录 (默认仓库根同级的 `CleanSoftTissue_ai_archive\<时间戳>\`, 可用 `-ArchiveRoot` 指定), 保留原相对路径结构, 然后从版本控制移除.

同时明确区分"AI 过程产物"与"极简声明式工具配置":

- 严禁入库 (过程产物): `.workbuddy/` 整目录, `.codebuddy/plans/`, `.agents/handoff/` 等计划, 审计, 会话记忆, 临时日志与运行期交接文件.
- 白名单入库 (声明式工具配置): 仅放行 `.agents/rules/`, `.agents/skills/`, `.codebuddy/rules/` 三个固定子目录, 通过 `.gitignore` 整体忽略加白名单反选管理 (`!.agents/rules/`, `!.agents/skills/`, `!.codebuddy/rules/`).

仓库内与 AI 相关的入库内容固定收敛为三类:

1. 仓库根 `AGENTS.md`: 跨工具共享的底层规则 (技术栈, 硬规则, 权限门, 书写规范, 多机同步).
2. 上述三处极简声明式工具配置: 承载 Antigravity 与 CodeBuddy 的双端隔离分工规则及 `grill-with-docs` 按需技能.
3. `Docs/` 下的人读工程文档: 长期有效的架构/治理结论, 含 `grill-with-docs` 产出的 `Docs/GLOSSARY.md`, `Docs/Decisions/ADR_*` 与 `Docs/grill-me/` 定稿结论 (均须登记进 `Docs/README.md`).

## 理由

- 计划文档与交接缓冲的生命周期是"当前任务", 不是"项目历史". 结论一旦定稿, 应提炼为 `Docs/Decisions/` 的 ADR, `Docs/GLOSSARY.md` 的术语定义或 `Docs/grill-me/` 的定稿方案, 过程记录本身无长期价值.
- 三份 `.codebuddy` 目录是 IDE 打开层级不一致的副产物, 扁平化后工作区根即仓库根, 只会产生一份, 且过程目录被忽略.
- 归档在本机而不是直接删除: 历史计划里仍有未落地的想法 (例如战斗重构的分支方案), 用户需要时可查, 但不该占用仓库体积与注意力.
- 为什么白名单放行三处声明式配置: Antigravity 与 CodeBuddy 都会读取 `AGENTS.md`, 若把双端分工指令与按需触发的 `grill-with-docs` 技能全塞进 `AGENTS.md`, 会造成两侧规则串台并浪费每次会话上下文; 仅放行三个固定配置子目录, 既可三机同步开箱即用, 又能保持双端规则物理隔离且不引入过程产物噪音.

## 后果

- 归档脚本 `Tools\archive_ai_docs.ps1` 默认演练, 打印将复制与将移除的文件清单; 加 `-Execute` 才执行.
- 迁移顺序上必须先归档再扁平化, 否则仓库根 `.codebuddy` 与工程内 `.codebuddy` 会在合并时冲突; 白名单声明式配置统一在扁平化完成后一次性落位.
- `.workbuddy/recompile_gamemode_bp.py` 之前被白名单入库, 属旧工具一次性调试脚本, 一并移出.
- `.gitignore` 采用整目录忽略加白名单反选策略: `.workbuddy/` 完全忽略, `.agents/*` 仅放行 `rules/` 与 `skills/`, `.codebuddy/*` 仅放行 `rules/`.
- 需要长期留痕的技术结论与领域术语必须写进 `Docs/` 并登记 `Docs/README.md`, 否则下次会话不可见; 这一条靠 `AGENTS.md` 与 `grill-with-docs` 技能共同约束.

## 被否方案

- 集中到 `.ai/` 入库全部 AI 文档: 目录归属清晰了, 但过程产物导致的仓库体积与噪音不变.
- 彻底零工具目录入库 (全部硬写进 `AGENTS.md`): 导致 Antigravity 与 CodeBuddy 规则无法物理隔离, 且按需技能被迫常驻上下文.
- 直接删除历史过程产物: 丢失未落地想法, 且不可恢复.
