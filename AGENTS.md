# AGENTS.md - CleanSoftTissue开发规范

> 任何任务与本文件冲突时，立即停下并明确告诉我。
> 需求或定位与历史文档冲突时，以本文件为准。
> 我只做方向决策与最终验收；逻辑、架构、数据、脚本、编译排错、日志分析、问题排查与文档等工作全部由AI负责，不推回给我。

## 项目定位与技术栈

- 定位：单人独立开发，联机+2D+策略+玩家对战类型的游戏。
- 引擎：UE5.8，只允许以`CleanSoftTissueEditor Win64 DebugGame`配置编译。
- 分层：C++负责框架、性能与稳定性；Lua（UnLua）负责高频迭代的玩法与数据驱动。
- 动画：采用Spine插件实现2D动画。
- 控制：AI通过UE5.8 MCP插件进行蓝图修改。

## 仓库与多机同步

GitHub私有仓库`https://github.com/UserNameIsNaiYou/CleanSoftTissue.git`是唯一权威源。
仓库根放`AGENTS.md`、`Docs/`、`Tools/`，UE工程位于单层`Game/`下（`Game/CleanSoftTissue.uproject`）。

- 入库文件禁止硬编码本机绝对路径；新脚本用`%~dp0`/`$PSScriptRoot`或环境变量定位。
- `Game/CleanSoftTissue.uproject`的`EngineAssociation`固定为别名`CSTEngine58`（若变成GUID或版本号立即改回），`.uproject`正常入库与diff。
- 换机按`Docs/Setup/NewMachineChecklist.md`执行三步：`Tools\setup_machine.bat` -> `Tools\build.bat` -> `Tools\check_machine.ps1`。
- 提交前跑`Tools\check_machine.ps1`，全PASS再提交；可用`Tools\install_hooks.bat`装成本地pre-commit钩子。

## 硬红线（最高优先级）

- 路径权限：任何任务的改动权限只能在`CST/CleanSoftTissue`路径下，不可越界。
- 插件权限：`Game/Plugins/`下任何文件的任何改动，行动前必须先问并获得我明确批准。
- 源码权限：`Game/Source/`严格遵守`prototype_permissions.yaml`，任何`NO`文件一律只读。
- 蓝图权限：蓝图只可以做配置，不可以写任何逻辑。
- 验收标准：无需AI编写或运行自动化测试，按约定配置编译通过即可，运行效果由我进编辑器实测。
- 修改汇报：必须列出仓库根下所有改动与产物（含`Game/`、根目录脚本、文档、配置等），不可漏报任何文件。

## 书写规范与代码范式

### 适用范围：

- `Game/Source/`下`Public/`、`Private/`的C++与`Build.cs`、Lua脚本。
- `AGENTS.md`、`Docs/`等给人看的文档。
- 自动生成的网页与引擎ini不在强制范围。

### 通用代码质量

任一项不达标即返工；确实做不到先问我，不可擅自降低标准。

- 命名：文件、类、函数、变量用完整英文单词，禁用`tmp`、`msg`、`setvalue`等无意义缩写。
- 性能：优先低复杂度算法，禁用`O(n^2)`及以上算法。
- 解耦：模块依赖单向，禁止循环依赖；跨模块走接口、委托或子系统，不直接持有对方实现。
- 范围控制：只改任务直接相关的代码，不顺手改无关模块，改动尽量小。

### 标点与注释

- 中文标点：
  - 任何涉及中文的地方（如Markdown文档、代码中文注释），统一使用中文全角标点（`：`、`，`、`。`等）。
  - 参照句式「定位：单人独立开发，联机+2D+策略+玩家对战类型的游戏。」，中英文或数字之间无需留空格。
  - 代码语法、路径、标识符以及`print`/`print_dev`英文日志继续使用ASCII标点。
- 注释格式：
  - 只用`//`，禁用`/* */`和`/** */`；多行注释连续写多行`//`。
  - `//`后不加空格，直接写内容（正确`//准备下一个行动`，错误`// 准备下一个行动`）。
- 注释内容：
  - 每个函数讲清职责即可，最多介绍复杂算法。
  - 头文件行尾注释已讲清的简单函数，`.cpp`不再重复抄写。
  - 不到万不得已，禁止写隐含前提、项目决策、历史原因、选型理由、防坑经验、关键节点提醒、执行顺序理由、同步要求、兼容背景和禁止事项。

### 通用C++规范

- 头文件路径：`#include`一律写相对`Public/`根的完整路径，例`#include "Base/Support/Log/CleanSoftTissueLog.h"`。
- 日志规范：只用`Base/Support/Log/CleanSoftTissueLog.h`的`print`/`print_dev`，禁用`UE_LOG`：
  - 正文只用ASCII英文，禁用中文和全角标点，开头手写`类名::函数名`（例`FCleanSoftTissuePlayback::StartBattle ...`）。
  - `print`：所有构建均打印（含Shipping），留给关键排障日志。
  - `print_dev`：仅Debug/Development/Editor生效，Shipping/Test编译为空，用于高频调试日志。

### C++结构范式（参照`CleanSoftTissueUnitVisualComponent`）

新增或重构C++模块时，优先沿用`Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.h/.cpp`的写法：

- 头文件紧凑分段：
  - 按职责把公开接口分组，用成对的`//模块名`收尾包裹（如`//生命周期`、`//骨骼加载`、`//朝向`、`//动画播放`、`//状态查询`、`//动画通知`）。
  - `UFUNCTION(...)`/`UPROPERTY(...)`与对应函数或字段尽量写在同一行，职责写成简短行尾`//注释`。
  - 所有私有成员变量在声明处给出明确默认值（`= nullptr`、`= false`、`= 1.0f`等）。
- 源文件对齐分区与匿名命名空间：
  - 文件私有常量（`constexpr`、`const FName`）与纯映射辅助函数收进顶部匿名`namespace`。
  - `.cpp`按与`.h`一一对应的模块分组，每组首尾用`//*******************************************************************模块名*******************************************************************//`分隔，块间空两行。
- 依赖收敛与不透明封装：
  - `.h`不暴露第三方插件或底层实现类型，成员用引擎基类不透明持有（如`TObjectPtr<UActorComponent>`/`TObjectPtr<USceneComponent>`），具体插件头只在`.cpp`中`#include`并局部`Cast`。
  - 对外事件走语义清晰的委托（如`OnAnimationFinished`、`OnAnimationEvent`），只透出`FName`、`FGameplayTag`或项目语义枚举。
- 生命周期与防守式实现：
  - 不需要Tick的组件在构造函数显式关闭`PrimaryComponentTick.bCanEverTick = false`。
  - 动态子组件懒创建并配合`MakeUniqueObjectName`，避免同帧销毁重建重名。
  - `EndPlay`统一`RemoveAll(this)`解绑委托、销毁动态组件并复位状态与指针。
  - 函数入口先校验参数与前置状态，不满足直接早退并按级别打`print`/`print_dev`。
  - 非循环异步或回调链路在失败分支也要保证通知闭环，避免调用方卡死。
  - 输出数组参数先`Reset()`再`Reserve()`后填充，避免脏数据残留与重复扩容。
- 改动暴露给Lua的C++接口或结构时，必须同步改好对应的Lua调用点。

## 源码权限与架构看板

- 唯一真源：`Docs/Architecture/prototype_permissions.yaml`。
- 看板工具：`Docs/Architecture/architecture_board.py`生成`Docs/Architecture/ArchitectureBoard.html`。
- 三档权限：
  - `YES`：可直接改。
  - `ASK`：改前先问，批准仅对本次点名的节点、文件和范围有效。
  - `NO`：绝对只读。
- 默认规则与切换：
  - 未收录进yaml或新增的源文件默认视为`YES`。
  - 权限切换只能由我自己改yaml；yaml与本规则冲突时，停下问我。
- 防绕过红线：
  - 只读分析和给方案不用批准，写文件前必须过权限门。
  - 批准计划，或回复“继续/修复/编译通过/顺手”，都不算解锁`NO`/`ASK`。
  - 解锁批准必须写清对象、范围和时效（默认仅当前任务，换会话或切子代理即失效）；子代理不得碰`NO`/`ASK`。
  - 遇到`NO`依赖导致编译失败，直接停下报错，不绕过、不扩散改动到未点名的相邻文件。
  - 发现已误改`NO`/`ASK`时立即停手，列出节点、文件和diff等我决定保留或回滚，严禁改yaml掩盖。
- 开工与收工流程：
  1. 开工前读`prototype_permissions.yaml`，列出`待改文件 -> 节点 -> 权限`清单；含`NO`或未批`ASK`立即停下只给方案。
  2. 开工前同时读`Docs/Architecture/prototype_notes.json`和`Docs/Architecture/prototype_edges.json`，核对备注（`note`）、设计约束（`constraints`）与设计依赖；确需突破约束先问我。
  3. 改过源码收工时，在仓库根运行`python Docs/Architecture/architecture_board.py`刷新看板，并跑`git status --short`核对每个改动文件的权限。
