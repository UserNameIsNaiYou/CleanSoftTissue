# AI 产物归档清单

> 记录时间: 2026-11-27. 读者: 人. 状态: 待执行.
> 依据: `Docs/Decisions/ADR_0003_AI过程产物不入库.md`.
> 执行: `Tools\archive_ai_docs.ps1` (默认演练), 归档默认写到仓库根同级的 `CleanSoftTissue_ai_archive\<时间戳>\`, 可用 `-ArchiveRoot` 指定别处.

## 1. 将移出版本控制的目录

`git ls-files` 实测: 共 45 个跟踪文件分布在 4 个目录.

| 目录 (相对仓库根) | 跟踪文件 | 内容 |
| --- | --- | --- |
| `.codebuddy/` | 1 | CodeBuddy 计划 1 篇 |
| `Game/CleanSoftTissue/.codebuddy/` | 7 | CodeBuddy 计划 7 篇 |
| `Game/CleanSoftTissue/Source/CleanSoftTissue/.codebuddy/` | 21 | 计划 20 篇加 `rules/load-agents/RULE.mdc` |
| `.workbuddy/` | 16 | 会话记忆 11 篇, 审计 3 篇 md 加 1 篇 txt, 一次性脚本 `recompile_gamemode_bp.py` |

目录下还有大量未跟踪文件 (build_verify 日志, run_verify 日志, tmp 文本等), 脚本会整目录搬走, 不只是跟踪文件.

## 2. 归档后的去向

```
<仓库根同级>\CleanSoftTissue_ai_archive\<yyyyMMdd-HHmmss>\
├─ .codebuddy\plans\...
├─ Game\CleanSoftTissue\.codebuddy\plans\...
├─ Game\CleanSoftTissue\Source\CleanSoftTissue\.codebuddy\...
└─ .workbuddy\memory\...  .workbuddy\audit\...
```

保留原相对路径, 便于按原位置定位. 归档目录在仓库之外, 不受 `.gitignore` 与清理命令影响.

## 3. 需要人工判断的两类内容

| 内容 | 处理建议 |
| --- | --- |
| `.codebuddy/rules/load-agents/RULE.mdc` | 内容是"开工先向上找仓库根 AGENTS.md". 扁平化后工作区根即仓库根, 该规则冗余, 可随目录一起归档. 若工具仍要求规则文件, 在工具侧单独写一份指向 `AGENTS.md` 的指针, 不入库. |
| `.workbuddy/memory/MEMORY.md` 与 10 篇日记 | 含已发生的环境事实 (引擎路径, Visual Studio 路径, 编译坑). 其中跨机有效且仍成立的部分已提炼进 `Docs/Setup/NewMachineChecklist.md` 与 `Docs/Repo/RepoGovernance.md`; 其余属历史过程, 归档即可. |

## 4. 执行后的校验

1. `git status --short` 只应出现被删除的 45 个文件与 `.gitignore` 修改.
2. `git ls-files | Select-String '\.codebuddy|\.workbuddy'` 应无输出.
3. 归档目录内文件数应等于原目录文件数.
4. 仓库根与工程根下不再存在 `.codebuddy` / `.workbuddy` 目录.
5. 跑 `Tools\check_machine.ps1`: "AI process files still tracked" 那条警告应消失.

## 5. 回滚

归档执行后若发现误删:

1. 把归档目录内对应子目录搬回原位置.
2. `git reset HEAD -- .` 撤回索引变更, 或 `git checkout HEAD -- <路径>` 恢复跟踪状态.
3. 本次不产生历史重写, 不需要 `git reset --hard`.
