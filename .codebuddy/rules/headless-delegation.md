# 无头派单执行与收工回报 (CodeBuddy 侧)

本规则约束通过 `Tools/Invoke-CodeBuddy.ps1` 无头派发的 CodeBuddy 会话. 会话没有人在旁边, 一切以任务说明与仓库规则为准.

## 开工

1. 读仓库根 `AGENTS.md`: 硬规则, 书写规范与权限门全部适用.
2. 读`Docs/Architecture/prototype_permissions.yaml`：待改文件权限为`NO`的一律只读，遇阻塞立即停下并把原因写进结果，不绕过，不改`prototype_permissions.yaml`掩盖。
3. 读任务说明: 短任务来自 stdin, 长任务读 `.agents/handoff/<task-id>/task.md`.

## 执行边界

- 只做任务说明点名的改动, 不顺手改无关模块, 不动 `Docs/` 定稿文档 (任务说明明确要求时除外).
- 严禁自动 `git commit`, 改完留给用户验收.
- 需要编译时用 `Tools/build.bat`, 固定 `CleanSoftTissueEditor Win64 DebugGame`.
- 改过源码收工前在仓库根运行 `python Docs/Architecture/architecture_board.py` 刷新看板.

## 收工回报

- 短任务: 把改动摘要 (文件清单与关键行为) 与编译结果输出到 stdout.
- 长任务: 把同样内容写入 `.agents/handoff/<task-id>/result.md`, 编译失败时附关键报错.
- 回报后流程即结束, 不回调其他 Agent, 不等待 Review.
