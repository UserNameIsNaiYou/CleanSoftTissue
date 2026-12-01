# ADR 0006: 战斗 UI 三轨 GAS 解耦与表现回传

> 记录时间: 2026-11-30. 读者: 人 + AI. 状态: 已定.
> 修订 2026-12-01: 第 2, 3 轨不再经过通用 `ASC`, 状态轨改由 HUD 直读 `GetGameplayTagCount`, 表现轨迁到 `UCleanSoftTissueBattleComponent::OnBattleFeedback`, 详见文末修订小节.

## 背景

`WBP_BattleHUD.lua` 原先依赖一个大杂烩结构体回调 (`HandleFeedback`) 同步血条, 能量, 护盾, 飘字与战报日志. 上轮重构精简 `BattleFlowComponent` 后该通道已断开, 场上伤害与血量无法同步到 HUD.

如果重新在 `BattleFlowComponent` 上加一个 `FBattleFeedbackEvent` 聚合结构体, 会让流程组件再次耦合血量, 暴击, 护盾等数值细节, 也偏离 UE GAS 原生设计.

## 决策

战斗 UI 同步彻底放弃单一聚合结构体, 拆成 UE GAS 标准三轨, 统一通过 `Base` 层 `UCleanSoftTissueAbilitySystemComponent` 提供极薄的 `BlueprintAssignable` 转发给 Lua / UMG (保持 `Base` 层零 `Gameplay` 依赖):

1. **持久数值轨 (`HP / Shield / Energy / MaxEnergy`)**:
   - 监听 GAS 原生 `GetGameplayAttributeValueChangeDelegate`, 由 `ASC` 转发动态委托 `OnAttributeValueChanged(AttributeName, NewValue, OldValue)`.
   - 血条, 护盾条与能量条永远以 GAS 属性集为唯一真源, 普攻, 大招, 反击, DoT, 吸血任何来源都不会漏刷.
2. **持久状态轨 (`Battle.State.*`)**:
   - 监听 GAS 原生 `RegisterGameplayTagEvent(Tag, NewOrRemoved)`, 由 `ASC` 转发动态委托 `OnGameplayTagChanged(Tag, NewCount)`.
   - 眩晕, 灼烧等持续状态图标与提示直接跟随 Tag 生命周期自动亮灭.
3. **瞬态演出轨 (伤害飘字, 暴击, 连击, 闪避, 治疗, 护盾获得, 击晕)**:
   - 结算落地时通过 GAS 原生 `ASC->ExecuteGameplayCue(GameplayCueTag, FGameplayCueParameters)` 触发, 并在 `ASC` 侧将 `CueTag` 与 `FGameplayCueParameters` (`RawMagnitude`, `NormalizedMagnitude`, `AggregatedSourceTags`) 转发至动态委托 `OnGameplayCueExecuted`.
   - 约定 5 个原生 Cue 标签 (严格遵守 UE `GameplayCue.` 前缀):
     - `GameplayCue.Battle.Damage` (`RawMagnitude` = 伤害值, `NormalizedMagnitude` = 护盾吸收量, `AggregatedSourceTags` 携带暴击/连击/反击/灵宠/DoT 标记)
     - `GameplayCue.Battle.Dodge` (闪避)
     - `GameplayCue.Battle.Heal` (`RawMagnitude` = 治疗或吸血量)
     - `GameplayCue.Battle.Shield` (`RawMagnitude` = 新增护盾量)
     - `GameplayCue.Battle.Stun` (击晕触发或被控跳过)

## 理由

- `BattleFlowComponent` 只管队列, 回合和单位表, 不再沾任何血量, 伤害或飘字逻辑.
- 三轨职责清楚: 数值改了刷条, Tag 变了切状态, Cue 响了播飘字和战报. 后续加新技能或新 Buff, UI 不需要改胶水代码.
- 完全对齐 UE GAS 官方实践 (类似 Lyra 思路), 个人练手与面试展示价值高.

## 后果

- `UCleanSoftTissueAbilitySystemComponent` 新增 3 个通用动态委托与注册辅助函数 (`YES` 节点, 不新增任何战斗层依赖).
- `Game/Config/DefaultGameplayTags.ini` 与 `CleanSoftTissueBattleGameplayTags` 新增 `GameplayCue.Battle.*` 与瞬态标记子标签.
- `WBP_BattleHUD.lua` 在 `OnBattleStarted` 后取到双方主角 `ASC` 绑定三轨委托, 离开舞台或重开时统一解绑.

## 被否方案

- **在 `BattleFlowComponent` 新增 `OnBattleFeedback(FBattleFeedbackEvent)`**: 改动最少但属于妥协做法, 把所有表现和状态塞进单一结构体, 破坏 GAS 唯一真源并污染流程组件边界.
- **复用 `ASC->HandleGameplayEvent` 同时承载逻辑事件与 UI 飘字**: 少配一层 `GameplayCue.*` 标签, 但会把逻辑触发 (被动 GA) 和纯表现 (飘字/战报) 混在同一条通道里, 后期难拆分.

## 2026-12-01 修订

通用 `ASC` 只保留属性读取与属性变更委托, 不再做 Tag 与 Cue 转发:

1. **持久数值轨**: 不变. `OnAttributeValueChanged(AttributeName, NewValue, OldValue)` 仍由 `ASC` 转发; 具体订阅哪些属性由 HUD 调 `WatchAttributeByName` 自己声明, 战斗侧不再写死订阅列表.
2. **持久状态轨**: 删除 `OnGameplayTagChanged` 与 `WatchGameplayTag`. HUD 每帧对 `Battle.State.Stunned` 与 `Battle.State.Burn` 调引擎自带的 `UAbilitySystemComponent::GetGameplayTagCount` 做脏检查, 只在布尔翻转时刷新状态行. 该函数本身是 `BlueprintPure`, 不需要 Base 层再包一层.
3. **瞬态演出轨**: 删除 `OnGameplayCueExecuted`, `ExecuteLocalGameplayCue` 与 `FGameplayCueParameters` 转发. 战斗侧改为 `UCleanSoftTissueBattleComponent::EmitBattleFeedback(FeedbackTag, Magnitude, SourceFlags)` 广播 `OnBattleFeedback`, HUD 绑定该委托消费. 表现标签仍用 `GameplayCue.Battle.*` 与 `Battle.CueFlag.*`, 名字不变.

原因: `GameplayTagEvent` 与 `GameplayCueParameters` 只在战斗里有意义, 挂在 Base 层通用 `ASC` 上属于过度设计; 表现事件的发生单位本身就有战斗组件, 由该组件广播更贴合归属, 也让 `ASC` 的公开面等于 Lua 真正需要的那几个函数.
