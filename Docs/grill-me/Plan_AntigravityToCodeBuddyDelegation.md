# 反重力 -> CodeBuddy 单向协同与 grill-with-docs 方案

> 记录时间：2026-11-27。读者：人 + AI。状态：已废弃（已取消向 CodeBuddy 派单机制，对应规则与派单脚本已移除，现由 Antigravity 直接实施）。
> 适用范围: 仓库根工具链与文档协同层, 不涉及 `Source` 源码; 扁平化整理时本文迁入 `Docs/grill-me/` (`Docs/Architecture/` 保持只放看板工具).

## 1. 背景与目标

本机及多台开发机同时使用 Google Antigravity (反重力) 与 CodeBuddy. 目标是建立一套极简, 低摩擦, 三机通用的工作流, 同时打通三件事:

1. 仓库治理与目录扁平化 (`Docs/Repo/RepoGovernance.md`, `ADR_0001~0003`).
2. 反重力出方案 -> CodeBuddy 执代码的**默认单向交接**, 去掉冗余兜底与强制回环.
3. 定制版 `grill-with-docs` 技能, 在开大系统或重构前通过拷问对齐决策, 实时沉淀术语表与硬架构 ADR.

已实测核实的技术前提:

- CodeBuddy CLI 可用, 支持 `-p/--print` 无头模式, `--output-format json`, `--json-schema`, `--permission-mode acceptEdits`, `--bg` 后台会话, `--name`, `ps` / `logs` / `kill`.
- Windows PowerShell 默认执行策略会拦截全局 npm 的 `codebuddy.ps1` (`PSSecurityException`), 必须统一调用 `codebuddy.cmd` (或由脚本从 `PATH` 动态探测 `codebuddy.cmd` / `codebuddy.exe`), 不可写死盘符路径.
- `Tools/` 下 `.ps1` 与 `.bat` 强制只写 ASCII (Windows PowerShell 5.1 在文件无 BOM 时按 GBK 解码, 含中文直接报错).
- 规则物理隔离: Antigravity 自动加载 `.agents/rules/` 与 `.agents/skills/`, 不读 `.codebuddy/rules/`; CodeBuddy 读 `.codebuddy/rules/`, 不读 `.agents/rules/`; 双方共享仓库根 `AGENTS.md`.

## 2. 角色边界与默认单向流程

| 维度 | 反重力 (Antigravity) | CodeBuddy |
| --- | --- | --- |
| 核心职责 | 读代码调研, 跑 `grill-with-docs` 出方案, 维护 `Docs/`, 派发执行任务 | 按方案写 `Game/Source/` / `Lua` / 蓝图, 调 UnrealMCP (13377), 编译与刷看板 |
| 默认写入范围 | 纯文档 (`Docs/GLOSSARY.md`, `Docs/Decisions/`, `Docs/grill-me/`, `Docs/README.md`) | 代码, 蓝图, 配置, 看板刷新 |
| 事后接手 | 默认不强制回传 Review; 仅在用户主动要求时看 `git diff` Review 或接手修复 | 完成后输出改动摘要与编译结果即结束 |
| 共同底线 | 严禁并发同时写入; 双方均遵守 `AGENTS.md` 与 `prototype_permissions.yaml` 权限门 | 同左 |

默认单向主流程:

```text
用户: 提出需求 (大系统/重构时触发 grill-with-docs)
  |
  +- 反重力: 读代码与 Docs/GLOSSARY.md, 逐题拷问对齐决策
  |    -> 实时更新 Docs/GLOSSARY.md, Docs/Decisions/ADR_0004+, Docs/grill-me/<主题>.md, Docs/README.md
  |    -> 如需写代码, 生成精简任务说明, 经用户确认后调 Tools/Invoke-CodeBuddy.ps1 派单
  |
  +- CodeBuddy: 读任务说明与 AGENTS.md 权限门 -> 改代码 -> Tools/build.bat -> 刷 ArchitectureBoard
  |    -> 汇报结果 (到此默认流程结束, 不再自动调回反重力)
  |
  +- 用户: 验收或决定是否 commit (仅在需要时手动叫反重力 Review 或接手)
```

## 3. 新增文件与入库边界 (扁平化后一次性落位)

按修订后的 `ADR_0003`, 工具私有目录默认忽略, 仅白名单放行三处声明式配置入库:

```gitignore
.workbuddy/
.agents/*
!.agents/rules/
!.agents/skills/
.codebuddy/*
!.codebuddy/rules/
```

新增与归位清单 (全部路径相对扁平化后的仓库根):

| 路径 | 作用 | 是否入库 |
| --- | --- | --- |
| `Tools/Invoke-CodeBuddy.ps1` | 轻量 CLI 派单器 (纯 ASCII, 自动查找 `codebuddy.cmd`, 统一封装短任务管道与长任务 `--bg`) | 是 |
| `.agents/rules/delegate-to-codebuddy.md` | 反重力侧规则: 何时派给 CodeBuddy, 如何避免并发写, 单向交接不强制回环 | 是 |
| `.agents/skills/grill-with-docs/SKILL.md` | 定制版 `grill-with-docs` 技能 (见第 5 节) | 是 |
| `.codebuddy/rules/headless-delegation.md` | CodeBuddy 侧无头执行与收工回报约定 | 是 |
| `Docs/GLOSSARY.md` | 全局领域术语表 (玩法 + 架构单一词汇真源, 无实现细节) | 是 |
| `Docs/grill-me/` | `grill-with-docs` 产出的定稿设计方案目录 (只放定稿, 不放过程) | 是 |
| `.agents/handoff/` | 长后台任务的临时 `task.md` / `result.md` 缓冲, 运行期按需自动创建 | 否 (被 `.agents/*` 忽略) |

## 4. CLI 调用策略与三机兼容

- **权限模式**: 固定 `--permission-mode acceptEdits`, 严禁使用 `-y` / `bypassPermissions`, 严禁自动 `git commit`.
- **短任务 (调研, 小改动, 不涉及 UE 全量编译)**: 通过 CLI stdin 管道传 UTF-8 任务文本, `codebuddy.cmd -p --output-format json --permission-mode acceptEdits`, 直接拿回结构化输出, **零临时文件**.
- **长任务 (改 C++ 并跑 UE 编译)**: 通过 `--bg --name <task-id>` 后台运行; `Tools/Invoke-CodeBuddy.ps1` 按需创建 `.agents/handoff/<task-id>/` 并写入 UTF-8 无 BOM 的 `task.md`, CodeBuddy 完成后将结果写入 `result.md`, 避开 Windows 命令行中文引号转义与长编译超时问题.
- **并发控制**: 派发前用 `codebuddy.cmd ps` 确认当前无活跃写入会话, 同一时间只允许一个写入方.
- **多机同步**: `Tools/Invoke-CodeBuddy.ps1` 用 `$PSScriptRoot` 定位仓库根, 用 `Get-Command codebuddy.cmd, codebuddy.exe` 自动找 CLI, 零本机绝对路径. `.agents/handoff/` 属单次运行缓冲不跨机同步, 跨机交接依赖 Git 中的代码与 `Docs/` 定稿文档. `Tools/check_machine.ps1` 增补一条可选检测检查 `codebuddy.cmd` 是否可用.

## 5. 定制版 `grill-with-docs` 技能设计

仅在新开大系统 (修仙养成, 灵宠, 装备/背包, 离线挂机, 存档) 或核心重构时主动触发; 小迭代, 调 UI, 修明确 Bug 不使用.

四步执行约束:

1. **先查再问**: 先读 `Docs/GLOSSARY.md`, 相关 `Docs/Decisions/ADR_*`, `Docs/Architecture/prototype_permissions.yaml` 与目标代码; 能查到的事实绝不问用户.
2. **决策树逐题拷问**: 按前置依赖逐题提问并给推荐项; 发现与 `Docs/GLOSSARY.md` 或现有代码冲突的模糊用词立即点破; 触及 `NO` 权限源码节点提前标红提醒.
3. **克制落盘 (反重力直接写 `Docs/`)**:
   - 概念边界敲定 -> 实时更新 `Docs/GLOSSARY.md` (纯概念定义, 不写实现).
   - 满足"难逆转 + 缺上下文会困惑 + 做过真实权衡"三条 -> 新增 `Docs/Decisions/ADR_NNNN_<主题>.md` (从 `ADR_0004` 顺编, 遵守三行头与 ASCII 标点).
   - 整套设计定稿 -> 输出定稿摘要至 `Docs/grill-me/<主题>.md`, 并同次更新 `Docs/README.md` 索引.
4. **单向衔接执行**: 若随后需要写代码, 自动浓缩出可直接传给 `Tools/Invoke-CodeBuddy.ps1` 的任务说明, 用户确认后单向派发给 CodeBuddy.

## 6. 明确不做 (砍掉的过度设计)

- 不新建 `handoff_scope.py` 或重型"三道防线"包装 (由 `AGENTS.md` 权限门 + Git 历史直接托底).
- 不强制执行"反重力永不写任何文件" (纯文档 `Docs/` 由反重力直接维护; 必要时用户可手动让反重力接手修复).
- 不在 CodeBuddy 完成后强制自动回调反重力 Review.
- 不复活已废弃的 `.workbuddy/` 目录, 不建小写 `tools/` 目录.
- 不使用 `-y` / `bypassPermissions`, 不自动 `git commit`, 不并发多个写入会话.
- 不做 MCP server 包装, 不叠加 `--swarm` 外部委托.

## 7. 分阶段落地顺序

- **阶段 0 (文档口径对齐)**: 已完成 `ADR_0003`, `RepoGovernance.md`, `Docs/README.md`, `NewMachineChecklist.md` 与本文的口径统一.
- **阶段 1 (仓库治理与扁平化)**: 按 `Docs/Repo/RepoGovernance.md` 第 6 节顺序执行归档, 引擎解耦, 扁平化, 行尾规范化与构建验证, 并将 `Docs/Architecture/` 中 3 篇非看板方案文档迁入 `Docs/grill-me/`.
- **阶段 2 (多 Agent 与技能落位)**: 扁平化验收通过后, 在最终根目录一次性创建第 3 节所列的规则, skill, `Tools/Invoke-CodeBuddy.ps1`, 初始 `Docs/GLOSSARY.md`, 并在 `Tools/check_machine.ps1` 增加可选 `codebuddy.cmd` 检测.
