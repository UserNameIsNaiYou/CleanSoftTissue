# Plan: CleanSoftTissue 战斗最终定稿架构 (详细到每个 C++ 类与 Lua 脚本)

> 记录时间: 2026-11-30. 读者: 人 + AI. 状态: 生效.
> 修订 2026-12-01: 通用 `ASC` 只保留属性读取与属性变更委托; 状态 Tag 由 HUD 直读 `GetGameplayTagCount`; 瞬态表现改由 `UCleanSoftTissueBattleComponent::OnBattleFeedback` 广播. 以 `ADR_0006` 修订小节为准, 下文的拓扑图与时序图是 2026-11-30 的快照, 三轨相关连线按修订内容理解.
> 定位: 个人练手 + UE 客户端面试作品. 当前只聚焦**战斗模式完整跑通** (洞府/图鉴/内视冻结不投入, 战斗入口用临时变量组装对阵, 不依赖玩家存档).
> 决策依据: `AGENTS.md`, `ADR_0004`, `ADR_0005`, `ADR_0006`, `ADR_0007`, `Docs/GLOSSARY.md`.

---

## 1. 最终架构核心原则 (一句话定死边界)

1. **不做多余中间组件**: 不拆 `BattleStageComponent`, 不套 `BattleViewModel`, 不加 `UTurnDurationGameplayEffectComponent`, 并直接退役删掉 405 行的 `BattleBuffComponent`.
2. **保留全 GA 自主入队风格**: 5 个通用战斗 GA (普攻 / 大招 / 灵宠 / 死亡 / 被动) 延续 `ADR_0005` 自主订阅与入队; 跨回合 DoT/Buff 由 `Flow` 显式先推进 `ASC->AdvanceTurnEffects`, 再广播回合事件, 消除 DoT 与灵宠抢时序的竞态.
3. **回合制 GE 全内聚在 `ASC`**: 属性 Buff, 控制状态, 灼烧 DoT, 回合冷却统一用原生 `Infinite GE` + `ASC` 回合追踪表 (`ADR_0007`), 不改一行 UE 引擎源码.
4. **UI 想显示啥自己去绑**: `WBP_BattleHUD.lua` 直接订阅 `BattleFlowComponent` 流程委托, 双方主角 `ASC` 的属性变更委托与 `BattleComponent` 的表现反馈委托 (见 `ADR_0006` 修订), 不做 `FBattleFeedbackEvent` 妥协结构体.
5. **纯数据与临时配置驱动**: 战斗开战输入经 `ScenarioBattle` 提供的 C++ 安全方法写入, Lua 绝不直接创建或查询 `TMap<FGameplayTag, ...>` 规避 UnLua 反射哈希崩溃.

---

## 2. 完整依赖拓扑与核心时序

### 2.1 分层依赖全景 (严格单向, `Base` 零 `Gameplay` 依赖)

```mermaid
flowchart TD
    subgraph DATA["配置与资产真源"]
        DT["DT_Skill / DT_Monster / DT_Pet / DT_BattleEffect"]
        REG["DA_BattleSpineRegistry + M_BattleQuad + ui_bg_qianli"]
    end

    subgraph BASE["Base 层 (跨玩法通用, 零 Gameplay 依赖)"]
        CORE["GameMode / PlayerController / ScenarioSubsystem / UISubsystem / Log / GM / CommonLibrary"]
        UNIT["ACleanSoftTissueUnit (Character / Friendly / Enemy / Pet)"]
        UATTR["UCleanSoftTissueUnitAttributeSet (面板属性)"]
        VIS["UCleanSoftTissueUnitVisualComponent + SpineEventBridge"]
        ASC["UCleanSoftTissueAbilitySystemComponent (通用ASC + 回合制GE追踪 + GAS三轨动态委托)"]
        UNIT --> ASC
        UNIT --> UATTR
        UNIT --> VIS
    end

    subgraph BATTLE["Gameplay/Battle 层 (零多余中间组件)"]
        SCEN["ACleanSoftTissueScenarioBattle (入口 + 临时输入安全写入 + ShowUI/HideUI)"]
        FLOW["UCleanSoftTissueBattleFlowComponent (队列/回合 + 舞台相机/水墨背景/单位表 + SkillTable + 4流程委托)"]
        BCOMP["UCleanSoftTissueBattleComponent (4成员: 授技/激活/队列桥 + 挂卸BattleAttributeSet)"]
        BATTR["UCleanSoftTissueBattleAttributeSet (HP/Shield/Energy/Incoming + OnUnitDied)"]
        GA["UCleanSoftTissueBattleGA基类(缓存Lua表+ExecutedTriggerCount) + 5自主GA (Attack/Active/Pet/Death/Passive)"]
        HELPER["CleanSoftTissueBattleHelper (纯无状态静态库: 查表/GA解析/六维六抗公式/原子效果执行/Cue派发)"]
        GE["3通用GE: BattleDamageGE+Exec / BattleHealShieldGE / BattleBuffStatGE(原生Stacking)"]
        EFX["ACleanSoftTissueBattleEffectActor (Spine特效)"]

        SCEN --> FLOW
        FLOW -->|"Spawn/站位/骨骼 + ExecuteActionByTag"| UNIT
        FLOW -->|"跨回合先推进RoundStart GE"| ASC
        UNIT -.->|"ActionHandler委托"| BCOMP
        BCOMP --> ASC
        BCOMP --> BATTR
        BCOMP --> FLOW
        GA --> FLOW
        GA --> BCOMP
        GA --> HELPER
        HELPER --> GE
        HELPER -->|"ApplyTurnGameplayEffect + ExecuteLocalGameplayCue"| ASC
        HELPER --> EFX
        FLOW --> DT
        GE --> UATTR
        GE --> BATTR
        FLOW --> REG
    end

    subgraph LUA["Lua 层 (仅聚焦战斗, UI直绑)"]
        DATA_LUA["Lua/common/data.lua (读表 + 战斗临时变量组装)"]
        HUD["Lua/UserWidget/Battle/WBP_BattleHUD.lua (纯UI: 自绑Flow + 双方ASC三轨)"]
        DISP["Lua/gameplay/battle/skills/dispatcher.lua + hero_zhanxian_ult.lua"]

        DATA_LUA -->|"ClearPending/SetPendingBattleUnit"| SCEN
        HUD -->|"BeginBattle/FinishBattle"| SCEN
        FLOW -.->|"Started/Round/Action/Result"| HUD
        ASC -.->|"Attr / Tag / GameplayCue 三轨"| HUD
        GA -.->|"LuaModulePath非空时调用"| DISP
    end
```

### 2.2 单局战斗完整时序 (从点开战到死亡定格)

```mermaid
sequenceDiagram
    participant HUD as WBP_BattleHUD.lua
    participant SCEN as ScenarioBattle
    participant FLOW as BattleFlowComponent
    participant GA as 5个自主BattleGA
    participant SUB as SkillSubsystem + Rules
    participant ASC as 双方Unit ASC

    HUD->>SCEN: ClearPending + SetPendingBattleUnit (临时对阵)
    HUD->>SCEN: BeginBattle()
    SCEN->>FLOW: TryStartBattle(PendingStartBattleData)
    FLOW->>FLOW: SpawnBattleUnits (站位/Spine/朝向/Idle + 挂BattleComponent统一授技)
    FLOW-->>HUD: OnBattleStarted (HUD 取双方主角 ASC 绑定三轨委托)
    FLOW->>ASC: AdvanceTurnEffects(Battle.Tick.RoundStart)
    FLOW-->>HUD: OnBattleRoundChanged(1, MaxRound)
    loop 行动队列推进
        FLOW->>FLOW: 扣时间 -> 若跨回合先 AdvanceTurnEffects(RoundStart) 再广播 Round -> 重选最高优先级
        FLOW-->>HUD: OnBattleActionStarted
        FLOW->>GA: Unit->ExecuteActionByTag(ActionTag)
        GA->>ASC: 普攻/大招前 AdvanceTurnEffects(Battle.Tick.OwnerAction)
        GA->>GA: 播 Spine 动作, 等 show 打击帧
        GA->>SUB: show帧结算 (或转发 Lua OnHitFrame)
        SUB->>ASC: ApplyDamageGE / ApplyTurnGE / ExecuteLocalGameplayCue
        ASC-->>HUD: 自动触发 OnAttributeValueChanged / OnGameplayTagChanged / OnGameplayCueExecuted
        Note over ASC,GA: 若HP归零 -> OnUnitDied -> DeathGA 立即插队(最高优先级)
        GA->>FLOW: 动作播完 -> BattleActionFinished
    end
    FLOW->>GA: 激活 DeathGA -> 播完死亡动画定格末帧
    GA->>FLOW: StopBattleFromAbility -> ReturnBattleResult (保留场上单位定格)
    FLOW-->>HUD: OnBattleResultReturned -> 弹出结算窗
```

---

## 3. 逐类职责清单 (每个 C++ 类与 Lua 脚本做什么 / 不做什么)

### 3.1 `Base/` 稳定底座层 (全部保持零 `Gameplay/` 依赖)

| 类 / 文件 | 权限 | 现状处置 | 具体做什么 | 明确不做什么 |
| :--- | :---: | :---: | :--- | :--- |
| `ACleanSoftTissueGameMode` | `NO` | 保持不动 | 启动入口, 驱动初始 Scenario | 不写战斗或 UI 逻辑 |
| `ACleanSoftTissuePlayerController` | `NO` | 保持不动 | 玩家输入与视角控制宿主 | 不写战斗规则 |
| `UCleanSoftTissueScenarioSubsystem` / `ACleanSoftTissueScenarioBase` | `NO` | 保持不动 | 玩法切换 (`Scenario.Default` <-> `Scenario.Battle`) 与 `ShowUI / HideUI` 桥接 | 不认识具体战斗类 |
| `UCleanSoftTissueUISubsystem` | `NO` | 保持不动 | 按 `UIList` 主键 (`MainShell`, `hud`, `GM`) 开关 UMG | 不含界面逻辑 |
| `CleanSoftTissueLog.h` | `NO` | 保持不动 | 唯一日志出口 `print` / `print_dev` | 禁用 `UE_LOG` |
| `UCleanSoftTissueGMCheatManager` / `GMLibrary` | `NO` | 保持不动 | 编辑器调试命令框架 | 不承载正式玩法 |
| `UCleanSoftTissueCommonLibrary` | `YES` | 保持不动 | DataTable 读取等跨模块工具 | 不存运行时状态 |
| `ACleanSoftTissueUnit` 及子类 (`Character/Friendly/Enemy/Pet`) | `YES` | 保持不动 | 2D 单位通用壳: 持有 `ASC`, `UnitAttributeSet`, `VisualComponent`, 提供 `ExecuteActionByTag` 委托插座与 Spine 播放转发 | 不直接持有 `BattleComponent` |
| `UCleanSoftTissueUnitAttributeSet` | `YES` | 保持不动 | 通用面板属性 (四维, 六维六抗, 暴伤/最终/灵宠增减伤, 治疗加成) | 不放战中瞬态属性 (`HP/Shield/Energy/Incoming`) |
| `UCleanSoftTissueUnitVisualComponent` + `SpineEventBridge` + `SpineRegistryAsset` | `YES/NO` | 已补完兜底 | 加载 Spine 骨骼, 语义动画槽位映射 (`Idle/Attack/Skill/Hit/Death` 含 `player_140501` 兜底), 死亡末帧定格, 转发 `show` 与完成回调 | 不参与伤害计算 |
| **`UCleanSoftTissueAbilitySystemComponent`** | **`YES`** | **核心增强** | 1) **回合制 GE 驱动**: `ApplyTurnGameplayEffectSpecToSelf`, `AdvanceTurnEffects(TickPhaseTag)`, `GetRemainingTurnsByTag`, `ClearAllTurnEffects`, 绑 `OnAnyGameplayEffectRemovedDelegate()` 防驱散残留;<br>2) **GAS 三轨 UI 转发**: `OnAttributeValueChanged`, `OnGameplayTagChanged`, `OnGameplayCueExecuted` + `WatchAttribute / WatchGameplayTag / ExecuteLocalGameplayCue` | **严禁 `#include` 任何 `Gameplay/` 头文件** (推进时机统一用 `FGameplayTag`) |

---

### 3.2 `Gameplay/Battle/` 战斗业务层 (全部 C++ 类)

| 类 / 文件 | 权限 | 现状处置 | 具体做什么 | 明确不做什么 |
| :--- | :---: | :---: | :--- | :--- |
| **`ACleanSoftTissueScenarioBattle`** | `YES` | 已完成 | 战斗玩法入口: `OnEnter` 建舞台+`ShowUI("hud")`, `OnExit` 停战+`HideUI("hud")`+`ClearBattleStage()`; 缓存临时对阵输入并提供 Lua 安全写入/读取 (`ClearPendingStartBattleData / SetPendingBattleUnit / GetPendingBattleUnit`) | 不写行动队列和数值结算 |
| **`UCleanSoftTissueBattleFlowComponent`** + `FBattleActionQueueEntry` | `YES` | 微调增强 | 1) 维护速度行动队列 (`RemainingTime + bImmediate + 死亡最优先`) 与回合时钟;<br>2) 跨回合时**先显式推进存活单位 `ASC->AdvanceTurnEffects(Battle.Tick.RoundStart)`**, 再广播 `OnBattleRoundChanged`;<br>3) 管理 2D 正交相机, 水墨背景板 (`M_BattleQuad + ui_bg_qianli`), 单位 Spawn/4站位/骨骼/朝向与终局定格保留;<br>4) 广播 4 个流程委托 (`Started/Round/Action/Result`) | 不碰血量/伤害/暴击/飘字, 不读 `DT_Skill` |
| **`UCleanSoftTissueBattleComponent`** | `YES` | 瘦身清理 | 保持极简 4 成员 (`BattleAbilityHandlesByTag / Flow / BattleTeam / UnitTag`): 挂卸 `BattleAttributeSet`, 注册 `ASC` 监听的动态属性 (`HP/Shield/Energy/MaxEnergy`) 与状态 (`Stunned`), 按 `BattleSkillTags` 统一授技, 提供 `QueueActionBySpeed / QueueImmediateAction / NotifyActionFinished` 桥接; **删除创建与初始化 `BattleBuffComponent` 的代码** | 不存 Buff, 不查技能表, 不写主角/灵宠分支 |
| ~~`UCleanSoftTissueBattleBuffComponent`~~ | `YES` | **退役删除** | 原 405 行手动 Buff/DoT 记账全部由 `ASC` 原生回合制 GE 替代, 从代码树移除 | 彻底消失 |
| `UCleanSoftTissueBattleAttributeSet` | `YES` | 保持不动 | 战中动态资源 (`HP / Shield / Energy / MaxEnergy / IncomingDamage / IncomingHeal`), `PostGameplayEffectExecute` 结算扣盾扣血并广播 `OnUnitDied / OnDamageResolved / OnHealResolved` | 不放基础面板属性 |
| **`UCleanSoftTissueBattleGA`** | `YES` | 改造优化 | 战斗 GA 模板基类: Spine `show` 帧与完成帧等待, UnLua 5 钩子轻桥 (**缓存 `dispatcher` 表引用避免每次 `require`**), `TrySkipByStun` 改为直接查 `ASC` 状态 Tag 并调原生移除/发 `GameplayCue.Battle.Stun`, `TickOwnerActionBuffs` 改为调 `ASC->AdvanceTurnEffects(Battle.Tick.OwnerAction)` | 不写具体普攻/大招公式 |
| `UCleanSoftTissueBattleAttackGA` | `YES` | 保持微调 | 普攻与反击: 授技按速初排(反击不初排), 眩晕跳过, 推进 `OwnerAction` GE, 派发 `BeforeAttack`, `show` 帧调 `SkillSubsystem::ResolveHitByTag` + 充能, 播完判连击(上限5) + 反击插队 + 自身续排 | 不直接操作 HUD |
| `UCleanSoftTissueBattleActiveSkillGA` | `YES` | 保持微调 | 满能大招: 授技监听 `ASC` `Energy` 属性变化, 满能自主立即插队, 眩晕跳过保留能量, 推进 `OwnerAction` GE, 扣能量, `show` 帧执行 `DT_Skill` 原子效果 (或转 Lua `OnHitFrame`) | 不替代普攻队列 |
| `UCleanSoftTissueBattlePetActionGA` | `YES` | 保持不动 | 伴生灵宠主动技: 授技订阅 `Flow->OnBattleRoundChanged`, 按 `CooldownRounds` 自主立即插队, `show` 帧按主人攻击力结算原子效果 | 不参战受击, 不触发胜负 |
| `UCleanSoftTissueBattleDeathGA` | `YES` | 已完成 | 死亡结算: 授技订阅 `BattleAttributeSet->OnUnitDied`, 血量归零自主立即插队(队列最高优先), `BeginActionAnimation(Death)` 等播完定格末帧再调 `StopBattleFromAbility` | 不直接销毁单位 |
| `UCleanSoftTissueBattlePassiveGA` | `YES` | 保持不动 | 被动触发: 按 `DT_Skill.TriggerTiming` 自主订阅 `OnBattleStarted / RoundChanged / GAS Event / HP` 阈值, 瞬发原子效果不进队列 | 不占用行动队列 |
| ~~`UCleanSoftTissueBattleSkillSubsystem`~~ | `YES` | **已砍掉删除** | 原 896 行 `UWorldSubsystem` 已移除: `DT_Skill` 原生 `FindRow` 本就是 O(1) (归 `BattleFlowComponent`), 单场触发计数归 `BattleGA::ExecutedTriggerCount`, 其余无状态规则全部收进 `CleanSoftTissueBattleHelper` | 彻底消失 |
| **`CleanSoftTissueBattleHelper`** (`.h/.cpp`) | `YES` | **已收拢** | 纯无状态静态战斗工具与规则库: 查表/GA 解析, 单位与属性查询, 六维六抗与暴/连/闪/反/晕/吸/充能公式, 8 类原子效果执行, GE 与 `GameplayCue` 派发 | 不持有任何全局或世界实例状态 |
| `BattleDamageGE` + `BattleDamageExec` | `YES` | 保持不动 | 平滑乘法防御公式 (`Attack * Mul * (K / (K + Defense))`), 暴击/最终/灵宠乘区, 输出 `IncomingDamage` | 不做概率掷点 |
| `BattleHealShieldGE` | `YES` | 保持不动 | 瞬时治疗, 护盾, 能量变更, 固定伤害 (兼用于 DoT/HoT 周期 Instant GE) | 不做持续计时 |
| **`BattleBuffStatGE`** | `YES` | **升级** | 通用 `Infinite GE`: 支持属性加值 (`SetByCaller`) + 原生 `Stacking` (`AggregateByTarget`, 按层叠加) + 按需通过 `UTargetTagsGameplayEffectComponent` / 动态 GrantedTags 授予状态标签 (`Stunned / Burn / Buff / Debuff`), 供 `ASC` 回合驱动 | 不使用真实秒数 `HasDuration/Period` |
| `CleanSoftTissueBattleGameplayTags` | `YES` | **扩充** | 新增: 推进时机 (`Battle.Tick.RoundStart`, `Battle.Tick.OwnerAction`), 5 个原生 Cue (`GameplayCue.Battle.Damage/Dodge/Heal/Shield/Stun`), 6 个 CueFlag (`Battle.CueFlag.Crit/Combo/Counter/Pet/Dot/StunSkipped`), 状态标签 (`Battle.State.Burn`) | 不加冗余阵营前缀 |
| `CleanSoftTissueBattleTypes.h` / `SkillTypes.h` / `Helper.h` / `ConfigRows.h` | `YES` | 清理微调 | 战斗数据结构与 4 张配置表行结构 (`DT_Monster / DT_Pet / DT_Skill / DT_BattleEffect`); 移除已废弃的 `FBattleBuffInstance` 冗余字段 | 不加 `FBattleFeedbackEvent` |
| `ACleanSoftTissueBattleEffectActor` | `YES` | 保持不动 | 按 `DT_BattleEffect` 生成挂点/弹道 Spine 特效并在开战或播完时自毁 | 不参与数值结算 |
| `ACleanSoftTissueScenarioDefault` | `YES` | 冻结不动 | 仅作进入战斗前的临时选怪/布阵壳 | 不投入新开发 |

---

### 3.3 `Lua/` 脚本层 (仅聚焦战斗, 其余页面冻结)

| Lua 脚本 | 权限 | 现状处置 | 具体做什么 | 明确不做什么 |
| :--- | :---: | :---: | :--- | :--- |
| `Lua/MainEntry.lua` | `YES` | 保持不动 | Lua 虚拟机初始化入口 | 不写玩法 |
| `Lua/common/ui.lua` | `YES` | 保持不动 | UMG 控件查找, 显隐, 贴图与场景切换封装 | 不存战斗状态 |
| **`Lua/common/data.lua`** | `YES` | **精简聚焦** | 读 `DT_Monster / DT_Pet / DT_Skill`, 维护战斗模式**临时内存变量** (当前选中的怪/灵宠/回合上限/主角临时四维与大招 `Battle.Skill.Active.ZhanXian`), 通过 `ScenarioBattle:ClearPendingStartBattleData / SetPendingBattleUnit` 安全写入对阵输入 | **不读写玩家存档** (`SaveRead/SaveWrite` 停用或忽略), 不碰 `UE.TMap(UE.FGameplayTag,...)` |
| **`Lua/UserWidget/Battle/WBP_BattleHUD.lua`** | `YES` | **清理+直绑三轨** | 1) 删掉旧 PNG 序列帧, 前冲假动画 (`LungeTimer`), `VfxTimer`, 旧 `HandleFeedback` 死代码; 隐藏倍速/暂停按钮;<br>2) 直接绑 `Flow` 4 个流程委托;<br>3) 在 `OnBattleStarted` 通过 `flow:FindBattleUnit` 拿到双方主角 `ASC`, **UI 想显示啥自己绑**: 绑 `OnAttributeValueChanged` (刷双层残影血条/护盾/能量), 绑 `OnGameplayTagChanged` (显示眩晕/灼烧状态), 绑 `OnGameplayCueExecuted` (播伤害/暴击/连击/闪避/治疗/护盾/击晕飘字与战报日志); 重开/离场统一解绑 | 不维护假状态机, 不计算任何伤害公式 |
| `Lua/gameplay/battle/skills/dispatcher.lua` | `YES` | 保持不动 | 为配置了 `LuaModulePath` 的 GA 维护每实例独立 `State` 表并安全分发 5 个生命周期钩子 | 不写具体技能规则 |
| **`Lua/gameplay/battle/skills/hero_zhanxian_ult.lua`** | `YES` | **新增 (M2)** | 主角 Lua 定制大招"斩仙剑诀": 仅覆写 `OnHitFrame(self, ga)`, 按已损血量比例动态提高伤害倍率 (`150%~250%`) 落地伤害, 并经 `ASC->ApplyTurnGameplayEffectSpecToSelf` 给敌方挂 2 回合灼烧 DoT | 不重写充能, 动画等待和入队 |
| `Lua/gameplay/battle/main.lua` | `YES` | 保持空壳 | 战斗场景 Lua 可选扩展口 | 不存状态 |
| `Lua/UserWidget/Main/PageBattlePrep.lua` / `WBP_MainShell.lua` | `YES` | 仅作入口 | 临时选怪/选灵宠点开战的最小入口 | 不做新 UI 扩展 |
| `PageHome.lua` / `PageLoadout.lua` / `PageCodex.lua` / `WBP_GM.lua` | `YES` | **冻结** | 按决策暂不关心, 不花精力维护 | 忽略 |

---

## 4. 权限门核对清单

| 操作 | 节点键 (`prototype_permissions.yaml`) | 对应文件 | 当前权限 | 状态 |
| :--- | :--- | :--- | :---: | :---: |
| 砍掉技能子系统并收拢至 Helper | `cls_UCleanSoftTissueBattleSkillSubsystem`, `ns_CleanSoftTissueBattleHelper` | 删除 `CleanSoftTissueBattleSkillSubsystem.h/.cpp`, 收拢至 `CleanSoftTissueBattleHelper.h/.cpp` | `YES` | **已完成** |
| 退役删除 Buff 组件 | `cls_UCleanSoftTissueBattleBuffComponent` | `Public/Gameplay/Battle/Framework/Component/CleanSoftTissueBattleBuffComponent.h`<br>`Private/Gameplay/Battle/Framework/Component/CleanSoftTissueBattleBuffComponent.cpp` | `YES` | 已放行 |
| 其余所有涉及文件 (`ASC`, `ScenarioBattle`, `BattleFlow`, `BattleComponent`, `BattleGA`, `BattleBuffStatGE`, `Tags`, `data.lua`, `WBP_BattleHUD.lua`, `hero_zhanxian_ult.lua`) | 见权限表 | 见第 3 节表 | **`YES`** | **全部已放行** |

---

## 5. 施工顺序 (严格小步, 每步编译通过进编辑器验画面)

1. **Step 0 (收尾当前 M1 链接, 1 分钟)**: 关闭 UE 编辑器补完链接, 进编辑器亲眼验收: 零 `GetValueTypeHash` 崩溃, 水墨千里江山背景显示正常, 主角+灵宠+怪物 Spine 骨骼全显示且按动作节拍打完一局, 死亡播完定格弹出结算窗.
2. **Step 1 (落地 `ASC` 内聚回合制 GE + GAS 三轨转发, 退役 `BattleBuffComponent`)**:
   - 登记 `ns_CleanSoftTissueBattleCombatRules: YES`;
   - 升级 `UCleanSoftTissueAbilitySystemComponent` (回合制 GE 追踪 + GAS 三轨动态委托);
   - 拆出 `CleanSoftTissueBattleCombatRules`, 瘦身 `BattleSkillSubsystem`, 升级 `BattleBuffStatGE`, 删除 `BattleBuffComponent`, `BattleFlowComponent` 跨回合显式先推进 `RoundStart` GE;
   - 同步编译通过.
3. **Step 2 (落地 M2 表现全亮 + 主角 Lua 大招 + 3 档演示怪)**:
   - `WBP_BattleHUD.lua` 清理死代码并直绑 `ASC` 三轨委托 (血条/残影/护盾/能量/状态/飘字/战报);
   - 写 `hero_zhanxian_ult.lua` 并更新 `DT_Skill_Import.csv` / `DT_Monster_Import.csv` 重新导入 DataTable;
   - 编译通过, 进编辑器实测 3 档怪 (小怪 / 高反击精英 / 带灵宠与大招 Boss), 确认全机制肉眼跑通且零报错日志.
