# AGENTS.md - CleanSoftTissue 开发规范

> 任何任务与本文件冲突时，立即停下并明确告诉我。
> 我只做方向决策与最终验收；逻辑、架构、数据、脚本、编译排错、日志分析、问题排查与文档等工作全部由 AI 负责，不推回给我。

## 项目定位与技术栈

- 定位：单人独立开发，联机+2D+策略+玩家对战类型的游戏。
- 引擎：UE 5.8，只允许以 `DebugGame Editor + Win64` 解决方案编译。
- 分层：C++ 负责框架、性能与稳定性；Lua（UnLua）负责高频迭代的玩法与数据驱动。
- 动画：采用Spine插件来实现2D动画。
- 控制：AI 通过 UE5.8 MCP插件进行蓝图修改。

## 硬规则（最高优先级）

- 任何任务的改动权限只能在CST/CleanSoftTissue路径下，不可越界。
- 修改汇报需要覆盖整个仓库：列出仓库根下所有改动与产物（含 `Game/`、根目录脚本、文档、配置等），不可以漏报任何一个文件。
- 插件目录 `Game/Plugins/` 下的任何文件的任何改动，在行动前必须先问并获得我明确批准。
- 代码目录 `Game/Source` 严格遵守 `prototype_permissions` 权限，任何 `NO` 文件一律只读。
- 蓝图只可以做配置，不可以写任何逻辑。
- 无需 AI 编写或运行自动化测试，交付保证只需按约定配置编译通过即可，运行效果由我进编辑器实测。
- 代码质量底线（任一项不达标就返工，确实做不到先问我，不可擅自降标）：
   - 注释：每个函数讲清职责即可，最多介绍复杂算法。
   - 命名：文件、类、函数、变量用完整英文单词，禁用 `tmp`、`msg`、`setvalue` 等无约定缩写。
   - 性能：优先低复杂度算法，禁用 `O(n^2)` 及以上算法。
   - 解耦：模块依赖单向，禁循环依赖；跨模块走接口、委托或子系统，不直接持有对方实现。
   - 范围控制：不顺手改无关模块，改动尽量小。

## 书写规范与代码范式

- 适用范围：
   - `Source` 下 Public / Private 的 C++ 与 Build.cs、Lua 脚本
  - `AGENTS.md`、`Docs/` 等给人看的文档；
  - 自动生成的网页与引擎 ini 不在强制范围。

### 标点、注释与文档风格

1. 中文标点规则：任何涉及中文的地方（如 Markdown 文档、代码中文注释），统一使用中文全角标点（`：`、`，`、`。`、`；`、`、`、`？`、`！`、`（）` 等），参照句式「定位：单人独立，纯单机 2D 修仙放置挂机游戏。」；中英文或数字之间无需留空格。代码语法、路径、标识符以及 `print` / `print_dev` 英文日志继续使用 ASCII 标点。
2. 注释格式：只用 `//`，禁用 `/* */` 和 `/** */`；多行注释连续写多行 `//`。
3. 注释紧贴斜杠：`//` 后不加空格，直接写内容（正确 `//准备下一个行动`，错误 `// 准备下一个行动`）
4. 头文件路径：`#include` 一律写相对 `Public/` 根的完整路径，例 `#include "Base/Support/Log/CleanSoftTissueLog.h"`、`#include "Gameplay/Battle/CleanSoftTissueRoster.h"`。

### C++ 编码范式（参照 `CleanSoftTissueUnitVisualComponent`）

后续新增或重构 C++ 模块时，优先沿用 `Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.h/.cpp` 的写法与组织方式：

1. 日志只用 `Base/Support/Log/CleanSoftTissueLog.h` 的 `print` / `print_dev`，禁用 `UE_LOG`：
   - 日志正文只用 ASCII 英文，禁用中文和全角标点，开头手写 `类名::函数名`（例 `FCleanSoftTissuePlayback::StartBattle ...`）。
   - `print`：所有构建均打印（含 Shipping），留给关键排障日志。
   - `print_dev`：仅 Debug / Development / Editor 生效，Shipping / Test 编译为空，用于高频调试日志。
2. 头文件紧凑分段：
   - 按职责把公开接口分组，用成对的 `//模块名` 收尾包裹（如 `//生命周期`、`//骨骼加载`、`//朝向`、`//动画播放`、`//状态查询`、`//动画通知`），扫一眼就能看清类的全部能力。
   - `UFUNCTION(...)` / `UPROPERTY(...)` 与对应函数或字段尽量写在同一行，职责说明写成简短行尾 `//注释`，避免在头文件里堆砌大段多行注释。
   - 所有私有成员变量在声明处给出明确默认值（`= nullptr`、`= false`、`= 1.0f` 等）。
3. 源文件对齐分区与匿名命名空间：
   - 文件私有常量（`constexpr`、`const FName`）与纯映射辅助函数收进顶部匿名 `namespace` 中，不污染类头文件与全局命名空间。
   - `.cpp` 按与 `.h` 一一对应的模块分组，每组首尾用 `//*******************************************************************模块名*******************************************************************//` 清晰分隔，块间空两行。
   - 头文件行尾注释已讲清的简单函数，`.cpp` 不重复抄写废话注释；仅在防坑原因、执行顺序约束、隐含前提或关键步骤处写短注（如防同名冲突原因、清标记与换轨的先后顺序）。
4. 依赖收敛与不透明封装：
   - `.h` 不暴露第三方插件或底层实现类型：成员变量用引擎基类不透明持有（如 `TObjectPtr<UActorComponent>` / `TObjectPtr<USceneComponent>`），具体插件头只在 `.cpp` 中 `#include` 并局部 `Cast`。
   - 对外事件走语义清晰的委托（如 `OnAnimationFinished`、`OnAnimationEvent`），只透出 `FName`、`FGameplayTag` 或项目语义枚举，不把底层类型泄漏给上层。
5. 生命周期与防守式实现：
   - 不需要 Tick 的组件在构造函数显式关闭 `PrimaryComponentTick.bCanEverTick = false`。
   - 动态子组件采用懒创建并配合 `MakeUniqueObjectName` 防止同帧销毁重建重名；`EndPlay` 统一 `RemoveAll(this)` 解绑委托、销毁动态组件并复位状态与指针。
   - 函数入口先校验参数与前置状态，不满足直接早退并按级别打 `print` / `print_dev`；非循环异步或回调链路在失败分支也要保证通知闭环，避免调用方卡死。
   - 输出数组参数先 `Reset()` 再 `Reserve()` 后填充，避免脏数据残留与重复扩容。
   - 注释不到万不得已，禁止写隐含前提、项目决策、历史原因、选型理由、防坑经验、关键节点提醒、执行顺序理由、同步要求、兼容背景和禁止事项。

## 源码权限与架构看板

- 唯一真源：`Docs/Architecture/prototype_permissions.yaml`。
- 看板工具： `Docs/Architecture/architecture_board.py` 生成 `Docs/Architecture/ArchitectureBoard.html`
- 三档权限：
  - `YES`：可直接改。
  - `ASK`：改前先问，批准仅对本次点名的节点、文件和范围有效。
  - `NO`：绝对只读。
- 未收录进 yaml or  新增的源文件默认视为 `YES`
- 权限切换：只能由我自己改 yaml
- 防绕过红线：
  - 只读分析和给方案不用批准；要写文件时进权限门。
  - 批准计划，或回复“继续 / 修复 / 编译通过 / 顺手”都不算解锁 `NO` / `ASK`。批准必须写清对象、范围和时效（默认仅当前任务，换会话或切子代理即失效；长期放开以 `YES` 写入 yaml）；子代理不得碰 `NO` / `ASK`。
  - 改动不得扩散到未点名的相邻文件或顺手修编译；遇到 `NO` 依赖导致编译失败，直接停下报错，不绕过。
  - 发现已误改 `NO` / `ASK` 时立即停手，列出节点、文件和 diff 等我决定保留或回滚，严禁改 yaml 掩盖。
  - yaml 与本规则冲突时，停下问我。
- 开工与收工：
  - 开工前先读 `prototype_permissions.yaml`，列出 `待改文件 -> 节点 -> 权限` 清单；含 `NO` 或未批 `ASK` 立即停下只给方案。
  - 开工前同时读 `Docs/Architecture/prototype_notes.json` 和 `Docs/Architecture/prototype_edges.json`，核对目标节点及相邻连线的架构备注（`note`）、设计约束（`constraints`）和设计依赖；不得违反 `constraints`，确需突破约束时先停下问我。
  - 改过源码收工时，在仓库根运行 `python Docs/Architecture/architecture_board.py` 刷新看板，并跑 `git status --short` 核对每个改动文件的权限。

## 多机同步与提交流程

GitHub 私有仓库 `https://github.com/UserNameIsNaiYou/CleanSoftTissue.git` 是唯一权威源。仓库根放 `AGENTS.md`、`Docs/`、`Tools/`，UE 工程在单层 `Game/` 下（`Game/CleanSoftTissue.uproject`）。

1. 入库文件禁止硬编码本机绝对路径；新脚本用 `%~dp0` / `$PSScriptRoot` 或环境变量定位。
2. `Game/CleanSoftTissue.uproject` 的 `EngineAssociation` 固定为别名 `CSTEngine58`（若变成 GUID 或版本号视为回归，立刻改回）；`.uproject` 正常入库与 diff。
3. 新机器执行一次 `Tools\setup_machine.bat "<engine-root>"`，注册 `HKCU\Software\Epic Games\Unreal Engine\Builds` 下的 `CSTEngine58` 并设置用户环境变量 `UE_ENGINE_DIR`（各机路径无需一致，引擎根目录统一走 `UE_ENGINE_DIR`，UnLua UBT props 兜底 `$(UE_ENGINE_DIR)\Engine`）。
4. 换机三步：`Tools\setup_machine.bat` -> `Tools\build.bat` -> `Tools\check_machine.ps1`，编译固定为 `CleanSoftTissueEditor Win64 DebugGame`。
5. 提交前跑 `Tools\check_machine.ps1`，全 PASS 再提交（检查盘符路径、别名、LFS、UTF-16 与行尾）；可用 `Tools\install_hooks.bat` 装成本地 pre-commit 钩子。
