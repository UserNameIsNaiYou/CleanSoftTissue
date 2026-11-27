# AGENTS.md - CleanSoftTissue AI 开发规则

> 每次开工先读本文件. 与本文件冲突, 或需要修改本文件时, 先停下问用户.

## 项目与技术栈 (已定, 勿擅改)

- 定位: 单人独立, 纯单机的 2D 修仙放置挂机游戏.
- 引擎 UE 5.8; 只允许 `DebugGame Editor + Win64` 编译.
- C++ 负责框架, 性能, 稳定性; Lua (UnLua 插件) 负责可热更, 高频迭代的玩法逻辑与数据驱动.
- 战斗: Battle 玩法行动队列驱动流程, GAS 执行技能与数值结算.
- 动画: Spine2D 骨骼; AI 接入: UE 5.8 官方 MCP 插件 (工程搭建时接入).

## 分工 (AI 是主要劳动力)

用户只做方向决策与最终验收. 以下环节默认全部由 AI 承担, 不设固定边界, 不推回用户: 逻辑 (玩法, 战斗, 系统), 架构 (模块划分, 类设计, 依赖方向, 目录结构), 数据 (数据表, 配置, 数据结构与数据流), 脚本 (构建, 工具, Lua 热更), 编译 (按约定配置编译并排查错误), 日志分析 (读日志自查漏洞), 兜底 (测试验证, 问题排查, 文档).

## 书写规范 (源代码与用户文档)

适用范围: `Source` 下 Public / Private 的 C++ 与 Build.cs, Lua 脚本, 以及给用户看的 AGENTS.md 等文档; 架构看板自动生成文件与引擎 ini 配置不在强制范围.

1. 标点只允许 ASCII: `,` `.` `:` `;` `?` `!` `(` `)`, 禁止全角标点 `，` `。` `：` `；` `、` `！` `？` `（）`. 句读分隔写 `, ` 与 `. `, 括号紧贴内容. 存量已全库清理, 新增与改动一律遵守.
2. 注释只用 `//`, 禁止 `/* */` 与 Doxygen 风格 `/** */`; 多行注释连续写多行 `//`.
3. 注释标记后不接空格, 直接接内容: 正确 `//准备下一个行动`, 错误 `// 准备下一个行动`. 文档里的示例同样遵守.
4. include 一律写相对 `Public/` 根的完整路径, 例 `#include "Base/Support/Log/CleanSoftTissueLog.h"`, `#include "Gameplay/Battle/CleanSoftTissueRoster.h"`.

## 硬规则 (最高优先级)

1. 蓝图只做配置, 不写任何逻辑.
2. 代码质量: 任一子项不满足即视为任务未完成, 必须返工; 确无法满足时先停下问用户, 不得擅自降标.
   - 注释: 每个函数写职责说明; 复杂算法与关键分支解释为什么这么写; 标点与 `//` 风格见书写规范.
   - 命名: 文件名, 类名, 函数名, 变量名用完整英文单词, 禁止 `tmp`, `mgr`, `hnd` 类无约定缩写; UE 前缀 `U/A/F/S/E/I` 照常保留.
   - 性能: 优先低时间复杂度算法与数据结构; 热路径禁止 `O(n^2)` 及以上遍历, 禁止重复查找; 容器按访问模式选型.
   - 解耦: 模块依赖必须单向, 禁止循环依赖; 跨模块通过接口, 委托, 子系统交互, 不得直接持有其他模块的具体实现.
   - 侵入控制: 不顺手修改无关模块, 改动范围最小化.
3. 改动权限: 插件目录 `Game/Plugins/` 内的文件, 修改前必须先问并获明确批准; 即使只是修 Bug 或小调整也必须先问. 源码文件的改动力度以 `prototype_permissions.yaml` 为准, 见下节.
4. 日志: 出口只有 `Base/Support/Log/CleanSoftTissueLog.h` 的 `print` / `print_dev` 两个宏, 禁止直接用 `UE_LOG`.
   - 正文只允许 ASCII 英文, 禁止中文与全角标点.
   - 正文以手写的 类名::函数名 开头, 例 `UCleanSoftTissueLogLibrary::Log(ECleanSoftTissueLogFlow::Battle, ECleanSoftTissueLogLevel::Display, TEXT("FCleanSoftTissuePlayback::StartBattle ..."))`.
   - `print(Flow, Level, Text)`: 任何构建都打印 (含 Shipping), 用于线上排障必须留痕的关键日志.
   - `print_dev(Flow, Level, Text)`: 仅 Debug / Development / Editor 生效, Shipping / Test 下整条语句编译为空, 参数不求值, 零开销, 用于高频调试日志.
5. 汇报范围: 整个仓库根 `CleanSoftTissue\` 下的所有产物与改动都要列出, 包括 `Game\`, `.workbuddy\`, `.codebuddy\`, 根目录脚本 / 文档 / 配置; 不得只报 `Game\CleanSoftTissue` 子目录.
6. 权限门: 任何权限为 `NO` 的文件绝对禁止写入, 包括注释, 格式, 编译修复, 调用点适配与测试补丁. `继续`, `按计划`, `修复`, `编译通过`, `顺手` 等表述都不构成批准. NO 转为可改必须先完成权限切换, 详见"架构看板与权限".

## 架构看板与权限 (唯一真源)

- 真源: `Docs/Architecture/prototype_permissions.yaml`. 每个节点键对应的 `NO` / `ASK` / `YES` 就是该节点所属源码文件的改动权限.
- 看板工具: `Docs/Architecture/architecture_board.py` 与生成的 `Docs/Architecture/ArchitectureBoard.html`. 用户在看板中点卡片徽章改权限并按 `Ctrl+S`, 会同步保存 `prototype_layout.json` 与 `prototype_permissions.yaml` 到 `Docs/Architecture/` (`python Docs/Architecture/architecture_board.py --serve` 实时服务模式免弹窗直写).
- `NO`: 绝对只读. AI 只能给方案并停下, 不得写入任何文件, 不得自行把 `prototype_permissions.yaml` 中的 NO 改成 YES. 必须先由用户在 `prototype_permissions.yaml` (或看板按 `Ctrl+S`) 完成权限切换, 或明确要求 AI 修改 `prototype_permissions.yaml` 并确认生效后, 才能改代码.
- `ASK`: 每次任务或每批写入前先问用户; 获批准后再改. 一次批准只对本次点名的节点, 文件和改动范围有效.
- `YES`: 可直接改.
- `prototype_permissions.yaml` 中未收录的源文件: 视为 NO. 新增源文件必须先向用户申请节点与权限, 在 `prototype_permissions.yaml` 中登记并设为 YES 或 ASK 后才能创建; 未获批准前不得先写文件再补权限.
- `Base/` 与 `Base/Support/` 下未来新增的节点默认 NO, 除非用户明确要求改成 YES.
- `prototype_permissions.yaml` 与本节或其它规则冲突时, 停下问用户.
- 用户授权改权限后: 用户可直接在看板改完按 `Ctrl+S` 或手改 `prototype_permissions.yaml`, 也可明确要求 AI 改. AI 改完必须立即列出权限差异, 并在写代码前重新读取 `prototype_permissions.yaml` 确认目标节点已生效. 临时授权结束后询问用户恢复原权限, 不得擅自保留 YES.
- 开工必做: 读取 `Docs/Architecture/prototype_permissions.yaml`, 确认每个目标文件所属节点的权限. 动手前必须列出 `待改文件 -> 节点 -> 权限` 清单; 只要目标含 NO 或未批准的 ASK, 立即停在批准门, 只能给方案, 不得写入任何文件.
- 收工必做: 改过源码文件后, 在仓库根运行 `python Docs/Architecture/architecture_board.py` 刷新 `ArchitectureBoard.html` (不会覆盖 `prototype_permissions.yaml` 已有权限). 同时运行 `git status --short`, 把每个改动文件映射到 `prototype_permissions.yaml` 中的节点权限并生成权限合规清单.
- 旧图 `ProjectFramework.drawio`, `GM架构图-Lua方案.drawio`, `GM设计图.drawio`, `多玩法框架设计图.drawio` 已废弃, 不再作为依据.

### 批准协议 (防绕过)

- 只读搜索, 分析和给方案不需要批准; 一旦需要写文件, 才进入权限门.
- 计划批准不等于权限批准. 用户批准 plan 或回复 `继续` 只允许继续处理 YES 范围, 不得据此修改 NO 或未批准的 ASK 文件.
- 用户批准必须同时写明: 节点或文件, 允许改动的行为范围, 一次性或长期. 缺少任一项时先问, 不得自行补全.
- 合法权限切换只有两种: 用户本人把 `prototype_permissions.yaml` 中目标节点改为 YES 或 ASK; 用户明确要求 AI 修改 `prototype_permissions.yaml` 后再改代码. 只口头允许改代码但未完成权限切换, 视为未通过批准门.
- 批准范围只覆盖用户点名节点对应的文件, 不得扩散到同模块相邻文件, 调用点, 测试, Editor 工具或编译错误修复; 需要扩散时重新申请.
- 授权默认只对当前任务有效. 任务结束, 上下文重置, 会话压缩或切换到子代理后失效; 长期授权必须以节点 YES 写入 `prototype_permissions.yaml`.
- 子代理不得修改 NO 或 ASK 文件, 不得引用主代理的口头批准. 主代理必须在委派前收窄文件范围并复核.
- 遇到 NO 依赖导致编译失败时, 立即停下报告阻塞; 不得以"让它先编译"或"临时改一下"为由绕过.
- 发现已经越权修改 NO 或 ASK 文件时, 立即停止后续改动, 列出节点, 文件和 diff, 等用户决定保留或回滚; 不得继续改动或擅自修改 `prototype_permissions.yaml` 掩盖.

## 多机同步

GitHub 私有仓库 `https://github.com/UserNameIsNaiYou/CleanSoftTissue.git` 是唯一权威源, 三副本路径各不相同. 仓库布局: 仓库根放 `AGENTS.md`, `Docs/`, `Tools/`; UE 工程在单层 `Game/` 下 (`Game/CleanSoftTissue.uproject`).

1. 入库文件禁止硬编码任何机器的绝对路径; 新脚本一律用 `%~dp0` / `$PSScriptRoot` 或环境变量定位路径.
2. 引擎标识由工程内的固定别名决定, 不随机器变化: `Game/CleanSoftTissue.uproject` 的 `EngineAssociation` 恒为 `CSTEngine58`. 每台新机器执行一次 `Tools\setup_machine.bat "<engine-root>"`, 它注册 `HKCU\Software\Epic Games\Unreal Engine\Builds` 下的同名值并设置用户环境变量 `UE_ENGINE_DIR`.
3. 引擎装在各机器的不同路径无需一致; 需要治理的只有写进仓库文件的路径. 引擎根目录 (含 `Engine\` 的那层) 统一走 `UE_ENGINE_DIR`, UnLua UBT 插件 props 的兜底为 `$(UE_ENGINE_DIR)\Engine`.
4. 换机三步: `Tools\setup_machine.bat` -> `Tools\build.bat` -> `Tools\check_machine.ps1`. 编译只允许 `CleanSoftTissueEditor Win64 DebugGame`, 由 `Tools\build.bat` 固化.
5. 提交前跑 `Tools\check_machine.ps1`, 全 PASS 再提交; 它检查盘符路径, 别名注册, 别名取值, LFS 完整性, UTF-16 与混合行尾. 可用 `Tools\install_hooks.bat` 装成本地 pre-commit 钩子.
6. `.uproject` 可正常入库与 diff, 不再需要"提交前剔除 uproject"的临时约定; 若发现 `EngineAssociation` 被写成 GUID 或版本号, 视为回归, 立即停下修回别名.
