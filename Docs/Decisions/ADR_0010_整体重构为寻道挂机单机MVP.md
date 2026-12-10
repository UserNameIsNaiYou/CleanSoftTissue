# ADR 0010：整体重构为《寻道挂机》单机 MVP

> 记录时间：2026-12-11。读者：人+AI。状态：已定。
> 演进关系：本决策取代`ADR_0008`的轻联网三玩法与服务端战报演出链路，回收`ADR_0009`方案D的战斗调度与视觉分级约束到单机实时战斗形态。

## 背景

`mvp.md`要求交付一个可在编辑器 Play 模式跑通的《寻道挂机》单机 MVP：10 层推图、5v5 全自动 1× 速实时战斗、灵光经济、4 池抽卡、12 部位装备与"下一场生效"配装快照，并且只复用旧项目的 Spine 资源与速度/回合上限源码。

旧仓库当时的主形态是"轻联网三玩法 + Go 权威服务端 + UE 战报回放"，与"MVP 就地可玩、纯本地 GAS"直接冲突；同时仓库 git 历史里保留着一套已被删除的客户端 GAS 实时战斗核（`bab688b^`），其中的速度路程队列与回合上限正是`mvp.md`要求"原样复刻"的那份源码。

## 决策

1. **仓库主形态直接重构为寻道挂机 MVP**，不做并存式新玩法线。旧业务物理删除：`Server/`整个 Go 服务端、大厅/对房/对局/商店/战绩（`Gameplay/Lobby`、`Gameplay/Match`）、网络子系统、战报回放链路（`BattlePlaybackComponent`、`BattleReplayTypes`、`BattleStageComponent`、旧`ScenarioBattle`）及其 Lua 页面。回退点：tag `pre-xundao-mvp`。
2. **从 git 历史复活旧 C++ GAS 战斗核作为地基**：`BattleFlowComponent`（`RoundDistance=10000`速度路程队列、30 回合上限、超时判负）、`BattleComponent`（授技与回合制 GE 记账）、`BattleHelper`（8 类原子效果与命中结算）、`BattleAttributeSet`、`DamageExec`、三个 GE 与五支 GA。引擎与插件依赖（GAS、Spine、UnLua）在`.uproject`与`Build.cs`中已就绪，无需改动插件。
3. **在复活底座上做 5v5 扩展，而不是新写一套调度**：新增槽位数组、阵亡前补、`Front/Middle/Back` 召唤插队与 5 单位上限、前排对撞寻靶、主角斩首判负、战报采集、`Damage.Indirect` 间接伤害通道、血线秘法边沿防抖、`EnergyRegen`/`HPRegen`两个属性与回合回血、`OnKill`触发时机、`TargetCount`群攻与 `SummonConfigID`召唤。
4. **表结构沿用并扩展，不重建 7 张新表**：保留`DT_Character`（主角/怪物/召唤物）、`DT_Trick`（招式）、`DT_Occultism`（秘法）、`DT_Pet`（灵宠）、`DT_BattleEffect`（特效），新增`DT_Floor`、`DT_Equipment`、`DT_GachaPool`；在`FSkillConfigRow`与`FOccultismConfigRow`上补充`mvp.md`要求的寻道字段（五分类、目标数、召唤、星级、三类触发器与三类效果、单场一次）。
5. **数据落盘走既有 CSV + 无头 commandlet 链路**：新增`-ImportXunDaoTables`模式，只按 CSV 重建 8 张表，不触碰 Spine 导入与世界资产；战斗与配装逻辑全部 C++，UI 表现层与逻辑解耦，按委托与只读查询对外供另一个会话实现白模与面板。
6. **命名与目录遵循`AGENTS.md`**：不建`XunDaoMVP/Data|Subsystems|Battle`平铺目录，改为`Public/Gameplay/XunDao/`与`Private/Gameplay/XunDao/`镜像；类名用`XunDao`全词前缀而非`XD`缩写。

## 理由

- **复用已存在且在线上验证过的源码，口径零偏差**：速度队列、同速`Sequence`稳定、回合上限判负这些细节重写必然跑偏，直接复活最省且最准。
- **物理删除优于并存**：旧在线链路带着 Go 服务端与 WebSocket，留着会持续误导入口、看板与权限清单，与"整体重构"的定位不符；git tag 保证可回退。
- **表结构沿用降低返工**：现有 60 行秘法、32 行招式、18 行角色与全部 Spine 资源可直接被新玩法引用，只需补列与补行。
- **UI 解耦是并行开发的必要条件**：另一个会话在做 1920×1080 白模，逻辑层只暴露委托与查询接口，双方互不阻塞。

## 后果

- `Docs/Architecture/prototype_permissions.yaml`中指向已删除文件的节点需要用户手工清理（AI 不改该文件）；刷新看板后会出现一批失效节点。
- `Docs/Architecture/prototype_notes.json`中关于 BattleFlowComponent、BattlePlayback、大厅与商城的备注已整体过期，需在看板侧刷新。
- 旧`ACleanSoftTissueScenarioBattle`、`ACleanSoftTissueScenarioDefault`暂留但不再被启动流程使用。
- UI（6 个面板、HUD、战报弹窗、抽卡面板、离线邮件、配装面板）不在本决策范围内，由并行的 UI 会话基于`UXunDaoEconomySubsystem`、`UXunDaoLoadoutSubsystem`、`UXunDaoGachaSubsystem`、`AXunDaoScenario`的委托实现。

## 被否方案

- **保留旧在线链路，另开一条 MVP 玩法线**：仓库会长期背两套入口与两套战斗形态，验收路径不唯一。
- **不复活旧核，照 Go 服务端语义重写 C++ 调度**：约 5000 行手写，速度队列与回合裁定的边界条件极易跑偏，且与现有 GA/GE 家族对接成本更高。
- **严格按`mvp.md`重命名重建 7 张表**：需重写 60 行秘法与全部引用，收益仅是表名一致，与"复用优先"冲突。
- **召唤物走 ISMC 轻量法相**：负责人明确要求严格照`mvp.md`全 Spine，同屏最多 10 套骨骼的性能风险由实测阶段再评估。
