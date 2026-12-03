# 派单给 CodeBuddy (Antigravity 侧)

反重力 (Antigravity) 主导调研, 拷问定稿与 `Docs/` 维护. 需要落地写代码时, 单向派发给 CodeBuddy, 派发即结束本侧流程. 设计定稿见 `Docs/grill-me/Plan_AntigravityToCodeBuddyDelegation.md`.

## 何时派单

- `grill-with-docs` 定稿方案后, 需要修改 `Game/Source/`, Lua, 蓝图或跑 UE 编译的执行类工作.
- 用户点名让 CodeBuddy 执行的明确小任务.
- 纯文档工作 (`Docs/GLOSSARY.md`, `Docs/Decisions/`, `Docs/grill-me/`, `Docs/README.md`) 不派单, 反重力直接写.

## 派单方式

- 统一通过 `Tools/Invoke-CodeBuddy.ps1` 派单, 不直接裸调 `codebuddy` CLI.
- 短任务 (调研, 小改动, 不涉及 UE 全量编译): 任务说明存为 UTF-8 文本文件, `Tools/Invoke-CodeBuddy.ps1 -TaskFile <path>`, 从 stdout 直接拿回 JSON 结果, 零临时文件.
- 长任务 (改 C++ 并跑 UE 编译): `Tools/Invoke-CodeBuddy.ps1 -TaskFile <path> -Background -TaskId <task-id>`, 任务说明写入 `.agents/handoff/<task-id>/task.md`, 结果回读同目录 `result.md`.

## 派单前检查

1. 列出待改文件与`Docs/Architecture/prototype_permissions.yaml`权限，含`NO`立即停止派单，只给方案等用户修改`prototype_permissions.yaml`解锁。
2. 脚本自动跑 `codebuddy ps` 确认无活跃写入会话, 同一时间全仓库只允许一个写入方.
3. 任务说明必须写清目标, 改动范围, 涉及文件, 权限门清单与验收标准.

## 单向交接, 不强制回环

- CodeBuddy 完成后输出改动摘要与编译结果即结束, 不自动调回反重力 Review.
- 仅在用户主动要求时, 反重力再看 `git diff` Review 或接手修复.
- 严禁反重力与 CodeBuddy 并发写仓库, 严禁 `-y` / `bypassPermissions`, 严禁自动 `git commit`.
