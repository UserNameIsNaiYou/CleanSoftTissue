# ADR 0007: ASC 内聚回合制 GE 并退役 BattleBuffComponent

> 记录时间: 2026-11-30. 读者: 人 + AI. 状态: 已修订 (2026-12-01 将回合制 GE 追踪从 Base ASC 迁入 BattleComponent).

## 背景

项目原先通过独立的 `UCleanSoftTissueBattleBuffComponent` (405 行) 手动维护 `ActiveBuffs` 哈希表来管理 Buff 叠层, 刷新, 剩余回合与 DoT 结算, 只是顺带借用 `Infinite GE` 给属性加值. 这种做法有三个明显问题:

1. 与 GAS 原生机制割裂: 叠层需要手动 `Remove` 旧 GE 再重新 `Apply` 新 GE, 驱散也容易与 `ActiveBuffs` 状态不同步.
2. 组件冗余: 额外多出一层 `BattleBuffComponent` 与 `BattleComponent` 并排挂在单位上, 且自己偷偷订阅 `OnBattleRoundChanged` 和 `OnUnitDied`, 加剧隐式回调竞态.
3. 业界另一条"直接改 UE 引擎 `GameplayAbilities` 插件源码替换 `FTimerManager`"的路线会破坏本项目基于 `UE_ENGINE_DIR` 的多机同步体系, 且要连带改造 `StartWorldTime` 与 `GetTimeRemaining`, 侵入成本过高.

## 决策

不修改 UE 引擎源码, 也不新建 `UGameplayEffectComponent` 蓝图扩展组件, 直接在跨玩法通用的 `UCleanSoftTissueAbilitySystemComponent` 内聚回合制 GE 驱动 (约 120 行), 并彻底退役删除 `UCleanSoftTissueBattleBuffComponent`:

1. **所有回合制 GE 均采用 `DurationPolicy = Infinite` + 原生 `Stacking` + 原生 `TargetTags` / `GameplayCues`**:
   - 属性叠加, 状态授予 (`Battle.State.Stunned`), 同源叠层与 Tag 驱散全部交给原生 GAS 处理.
2. **用 `FGameplayTag` 表达推进时机, 保持 `Base` 层零 `Gameplay` 依赖**:
   - `ASC` 维护轻量追踪表 `TArray<FTurnBasedEffectEntry>` (存 `FActiveGameplayEffectHandle`, `TickPhaseTag`, `RemainingTurns`, `MaxTurns`, `bRefreshTurnsOnStack`, 可选 `PeriodicSpecHandle`).
   - 对外只暴露 4 个通用接口:
     - `ApplyTurnGameplayEffectSpecToSelf(Spec, DurationTurns, TickPhaseTag, bRefreshTurnsOnStack, PeriodicSpecHandle)`
     - `AdvanceTurnEffects(TickPhaseTag)`
     - `GetRemainingTurnsByTag(GrantedTag)`
     - `ClearAllTurnEffects()`
3. **绑定原生移除委托防状态漂移**:
   - `ASC` 监听自身 `OnAnyGameplayEffectRemovedDelegate()`, 只要任意 GE 被原生驱散 (`RemoveActiveEffectsWithGrantedTags`) 或提前移除, 回合追踪表自动同步删除该 `Handle`.
4. **明确回合推进顺序, 消除隐式竞态**:
   - `BattleFlowComponent` 跨回合时先显式对存活单位调用 `ASC->AdvanceTurnEffects(Battle.Tick.RoundStart)` 结算 DoT 与回合制 Buff, 再广播 `OnBattleRoundChanged` 给灵宠 GA 等订阅者; 单位出手前由普攻/大招 GA 显式调用 `ASC->AdvanceTurnEffects(Battle.Tick.OwnerAction)`.

## 理由

- 一套机制统一属性 Buff, 眩晕控制, 灼烧 DoT, 技能回合冷却与原生驱散, 真正发挥 UE GAS 优势.
- 类和组件数量净减少 (删掉 405 行的 `BattleBuffComponent`, 不新增任何中间组件), `Base` 层仍保持零玩法依赖.
- 零引擎源码改动, 完全兼容多机同步与后续引擎升级.

## 后果

- 退役并删除 `CleanSoftTissueBattleBuffComponent.h` / `.cpp` (`YES` 节点), 同步清理 `BattleComponent`, `BattleGA`, `BattleSkillSubsystem` 中对它的引用.
- `CleanSoftTissueBattleBuffStatGE` 升级支持原生 `Stacking` 与按需授予状态 Tag (眩晕/灼烧/Debuff 等).
- `DefaultGameplayTags.ini` 与 `CleanSoftTissueBattleGameplayTags` 新增两个推进时机标签: `Battle.Tick.RoundStart`, `Battle.Tick.OwnerAction`.

## 被否方案

- **修改 UE 引擎 `GameplayAbilities` 插件源码替换 `FTimerManager`**: 引擎目录不在仓库版本控制内, 会破坏多机同步, 升级成本极高.
- **新增 `UTurnDurationGameplayEffectComponent` (UE5 GE 组件)**: 本项目走 `DT_Skill` 数据表 + 3 个通用 C++ GE 路线, 不会在编辑器里建几十个独立 GE 蓝图资产去手填回合数, 多建一个组件类只增加跳转负担.
- **保留独立 `BattleBuffComponent` 手写记账**: 与 GAS 原生叠层/驱散割裂, 且维持 400+ 行重复代码.

## 2026-12-01 补充修订

为保持 `Base` 层 `UCleanSoftTissueAbilitySystemComponent` 的纯正轻量定位 (仅承载基础属性读写, 外部通用 GE 挂载与 UI 三轨绑定), 原先内聚在 `ASC` 中的 `FTurnBasedEffectEntry`, `FTurnBasedEffectSpecOptions` 与 `TurnTrackedEffects` 追踪表迁入战斗生命周期组件 `UCleanSoftTissueBattleComponent`:
- `UCleanSoftTissueBattleComponent` 通过 `ASC->ApplyGameplayEffectSpecToSelf` 与 `ASC->OnAnyGameplayEffectRemovedDelegate()` 管理战中回合制 Buff/控制/DoT, 退战卸载组件时自动清理.
- 依然不恢复独立 `BattleBuffComponent`, 同时让 `Base` 层彻底不感知回合制战斗概念.
