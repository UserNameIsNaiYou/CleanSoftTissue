# AGENTS.md - CleanSoftTissue AI 开发规则

> 开工先读本文件. 与本文件冲突或需要修改本文件时, 先停下问用户.

## 项目与技术栈 (已定, 勿擅改)

- 定位: 单人独立, 纯单机 2D 修仙放置挂机游戏.
- 引擎: UE 5.8, 只允许 `DebugGame Editor + Win64` 编译.
- 分层: C++ 做框架, 性能与稳定性; Lua (UnLua) 做高频迭代的玩法与数据驱动.
- 战斗与表现: Battle 行动队列驱动流程, GAS 做技能与数值结算, Spine2D 做骨骼动画, UE 5.8 官方 MCP 插件接入 AI.

## 分工

用户只做方向决策与最终验收. 逻辑, 架构, 数据, 脚本, 编译排错, 日志分析, 问题排查与文档默认全部由 AI 负责, 不推回用户.

## 书写规范 (源代码与用户文档)

适用范围: `Source` 下 Public / Private 的 C++ 与 Build.cs, Lua 脚本, 以及 `AGENTS.md`, `Docs/` 等给人看的文档; 自动生成的架构看板与引擎 ini 不在强制范围.

1. 标点只用 ASCII: `,` `.` `:` `;` `?` `!` `(` `)`, 禁用全角标点 `，` `。` `：` `；` `、` `！` `？` `（）`. 句读用 `, ` 和 `. `, 括号紧贴内容.
2. 注释只用 `//`, 禁用 `/* */` 和 `/** */`; 多行注释连续写多行 `//`.
3. `//` 后不加空格, 直接写内容: 正确 `//准备下一个行动`, 错误 `// 准备下一个行动`. 文档示例同样遵守.
4. `#include` 一律写相对 `Public/` 根的完整路径, 例 `#include "Base/Support/Log/CleanSoftTissueLog.h"`, `#include "Gameplay/Battle/CleanSoftTissueRoster.h"`.
5. 文档写人话: `AGENTS.md` 和 `Docs/` 不只给 AI 看, 也给人看. 去掉 AI 味, 不用大词黑话包装简单事实, 不用排比套话和空泛总结, 同条规则只写一遍, 直接说清做什么, 不做什么和例外.

## 硬规则 (最高优先级)

1. 蓝图只做配置, 不写任何逻辑.
2. 代码质量 (任一项不达标就返工, 确实做不到先问用户, 不擅自降标):
   - 注释: 每个函数说明职责, 复杂算法与关键分支说明为什么这么写.
   - 命名: 文件, 类, 函数, 变量用完整英文单词, 禁用 `tmp`, `mgr`, `hnd` 等无约定缩写; 保留 UE 前缀 `U/A/F/S/E/I`.
   - 性能: 优先低复杂度算法, 热路径禁用 `O(n^2)` 及以上遍历和重复查找, 按访问模式选容器.
   - 解耦: 模块依赖单向, 禁循环依赖; 跨模块走接口, 委托或子系统, 不直接持有对方实现.
   - 范围控制: 不顺手改无关模块, 改动尽量小.
3. 插件目录 `Game/Plugins/` 下任何文件, 改前必须先问并获明确批准 (修小 Bug 也一样).
4. 日志只能用 `Base/Support/Log/CleanSoftTissueLog.h` 的 `print` / `print_dev`, 禁用 `UE_LOG`:
   - 正文只用 ASCII 英文, 禁用中文和全角标点, 开头手写 `类名::函数名` (例 `FCleanSoftTissuePlayback::StartBattle ...`).
   - `print`: 所有构建都打印 (含 Shipping), 留给关键排障日志.
   - `print_dev`: 仅 Debug / Development / Editor 生效, Shipping / Test 编译为空, 用于高频调试日志.
5. 汇报范围: 列出整个仓库根下所有改动与产物 (含 `Game/`, 根目录脚本, 文档, 配置等), 不只报子目录.
6. 不写自动化测试: 本项目不需要 AI 编写或运行自动化测试, 交付只保按约定配置编译通过 (改了暴露给 Lua 的 C++ 接口或结构时同步改好 Lua 调用点), 运行效果由用户进编辑器实测.
7. 源码权限: 严格遵守下节权限门, 任何 `NO` 文件一律只读.

## 源码权限与架构看板

- 唯一真源: `Docs/Architecture/prototype_permissions.yaml`. 看板工具 `Docs/Architecture/architecture_board.py` 生成 `Docs/Architecture/ArchitectureBoard.html` (`--serve` 模式支持在看板改完按 `Ctrl+S` 直写 `prototype_layout.json`, `prototype_visibility.json`, `prototype_notes.json`, `prototype_edges.json` 和 `prototype_permissions.yaml`). 旧 `.drawio` 图全部废弃.
- 三档权限:
  - `YES`: 可直接改.
  - `ASK`: 改前先问, 批准仅对本次点名的节点, 文件和范围有效.
  - `NO`: 绝对只读 (含注释, 格式, 编译修复, 调用点适配). 未收录进 yaml 的源文件视为 `NO`; 新增文件须先申请并在 yaml 登记为 `YES`/`ASK` 后再建; `Base/` 与 `Base/Support/` 未来新增节点默认 `NO`.
- 切换权限: 只能由用户自己改 yaml (或在看板 `Ctrl+S`), 或由用户明确指令 AI 修改. AI 改完必须列出差异并重读 yaml 确认生效; 临时放开的任务结束后, 询问用户是否恢复原权限.
- 防绕过红线:
  - 只读分析和给方案不用批准; 要写文件时进权限门.
  - 批准计划, 回复"继续 / 修复 / 编译通过 / 顺手"都不算解锁 `NO`/`ASK`. 批准必须写清对象, 范围和时效 (默认仅当前任务, 换会话或切子代理即失效; 长期放开以 `YES` 写入 yaml). 子代理不得碰 `NO`/`ASK`.
  - 改动不得扩散到未点名的相邻文件或顺手修编译; 遇到 `NO` 依赖导致编译失败, 直接停下报错, 不绕过.
  - 发现已误改 `NO`/`ASK` 时立即停手, 列出节点, 文件和 diff 等用户决定保留或回滚, 严禁改 yaml 掩盖.
  - yaml 与本规则冲突时, 停下问用户.
- 开工与收工:
  - 开工前读 `prototype_permissions.yaml`, 列出 `待改文件 -> 节点 -> 权限` 清单; 含 `NO` 或未批 `ASK` 立即停下只给方案.
  - 开工前同时读 `Docs/Architecture/prototype_notes.json` 和 `Docs/Architecture/prototype_edges.json`, 核对目标节点及相邻连线的架构备注 (`note`), 设计约束 (`constraints`) 和设计依赖; 不得违反 `constraints`, 确需突破约束时先停下问用户.
  - 改过源码收工时, 在仓库根运行 `python Docs/Architecture/architecture_board.py` 刷新看板, 并跑 `git status --short` 核对每个改动文件的权限.

## 多机同步

GitHub 私有仓库 `https://github.com/UserNameIsNaiYou/CleanSoftTissue.git` 是唯一权威源. 仓库根放 `AGENTS.md`, `Docs/`, `Tools/`, UE 工程在单层 `Game/` 下 (`Game/CleanSoftTissue.uproject`).

1. 入库文件禁止硬编码本机绝对路径; 新脚本用 `%~dp0` / `$PSScriptRoot` 或环境变量定位.
2. `Game/CleanSoftTissue.uproject` 的 `EngineAssociation` 固定为别名 `CSTEngine58` (若变成 GUID 或版本号视为回归, 立刻改回); `.uproject` 正常入库与 diff.
3. 新机器执行一次 `Tools\setup_machine.bat "<engine-root>"`, 注册 `HKCU\Software\Epic Games\Unreal Engine\Builds` 下的 `CSTEngine58` 并设置用户环境变量 `UE_ENGINE_DIR` (各机路径无需一致, 引擎根目录统一走 `UE_ENGINE_DIR`, UnLua UBT props 兜底 `$(UE_ENGINE_DIR)\Engine`).
4. 换机三步: `Tools\setup_machine.bat` -> `Tools\build.bat` -> `Tools\check_machine.ps1`. 编译固定为 `CleanSoftTissueEditor Win64 DebugGame`.
5. 提交前跑 `Tools\check_machine.ps1`, 全 PASS 再提交 (检查盘符路径, 别名, LFS, UTF-16 与行尾); 可用 `Tools\install_hooks.bat` 装成本地 pre-commit 钩子.
