# Plan: CleanSoftTissueBattleComponent 瘦身与全 GA 单表 Lua 混合重构

> 记录时间: 2026-11-29. 读者: 人 + AI. 状态: 生效.
> 规范依据: `AGENTS.md`, `Docs/Architecture/prototype_permissions.yaml`, `Docs/Decisions/ADR_0005_战斗组件瘦身与全GA数据Lua混合架构.md`, `Docs/GLOSSARY.md`.

## 1. 重构目标与减法清单

本次重构将 `UCleanSoftTissueBattleComponent` 从 1096 行 / 22 成员的"全能大组件"彻底收敛为纯粹的 **Unit ASC 战斗 GA 扩展 + `BattleFlowComponent` 队列交互桥**, 同步落地双属性集分层, 全能力单表 `DT_Skill` 统一入池, GA 初始化自主入队/事件化, 以及面向少量特殊技能的 UnLua 轻桥覆写机制.

### 1.1 `CleanSoftTissueBattleComponent.h` (原 217~238 行) 逐项减法清单

| 原成员变量 (217~238 行) | 处置 | 迁移去向 / 说明 |
| --- | --- | --- |
| `OwnerCharacterComponent`, `EnemyCharacterComponent`, `AllyPetComponent`, `EnemyPetComponent` | **彻底删除** | 新版 `BattleFlowComponent` 已停用 `BindBattlePeers`, GA 统一改查 `FlowComponent->FindBattleUnit / FindBattleUnitsByTag` |
| `PassiveSkillTags`, `PassiveSkillIds`, `NormalAttackSkillTag`, `ActiveSkillTag`, `PetActiveSkillTag`, `NormalAttackSkillId`, `ActiveSkillId`, `PetActiveSkillId`, `PetActionIntervalRounds` | **彻底删除** | 全能力统一由 `FBattleUnitData.BattleSkillTags` 注入并查单表 `DT_Skill`, 各 GA 自行处理间隔与触发 |
| `bTriggersBattleSettlementOnDeath`, `bIsPetUnit` | **彻底删除** | 由单位携带的 `BattleSkillTags` 组合 (灵宠不带死亡/反击 Tag) 与 `UnitTag` 自然表达 |
| `AttributeSet` | **移出组件成员** | 拆分为 Base 层 `UCleanSoftTissueUnitAttributeSet` (Unit 默认持有) + Battle 层 `UCleanSoftTissueBattleAttributeSet` (战中挂载至宿主 `ASC`, `EndPlay` 经 `ASC->GetSet` 卸载) |
| `SkillExecutor` | **移出组件成员** | 升格为全局单份 `UCleanSoftTissueBattleSkillSubsystem` (`UWorldSubsystem`), 消除每单位重复建表索引 |
| `ActiveBuffs` | **移出组件成员** | 抽离为独立轻量组件 `UCleanSoftTissueBattleBuffComponent`, 接管回合 Buff/DoT 记账与 `OnBattleRoundChanged` 结算 |
| `BattleAbilityHandlesByTag` | **保留 (核心 1)** | `TMap<FGameplayTag, FGameplayAbilitySpecHandle>`, 记录本局授予的 GA 标签与句柄, 保证 `O(1)` 激活与 `EndPlay` 定向卸载 |
| `BattleFlowComponent` | **保留 (核心 2)** | `TWeakObjectPtr<UCleanSoftTissueBattleFlowComponent>`, 队列入队/完结与场上单位查询入口 |
| `BattleFaction` (更名 `BattleTeam`) + 新增 `UnitTag` | **保留 (核心 3~4)** | 队列接口必需阵营参数 + 单位在 `Flow->BattleUnits` 中的唯一身份标签 (如 `Battle.Unit.Myself.Character`) |

最终 `UCleanSoftTissueBattleComponent` 仅保留 **4 个成员变量**, 删去全部 20 余个属性转发 Getter, 删去全部 Buff 逻辑, 删去 `HandleRoundChanged`, 删去 `HandleUnitDied`, 删去满能量静默劫持路由.

---

## 2. 目标架构与核心时序

### 2.1 分层依赖全景 (严格单向, 零越层)

```mermaid
flowchart TD
    subgraph DATA["配置真源 (单表主键 SkillTag)"]
        DTS["DT_Skill (RowName = SkillTag, 含 AtomicEffects + 可选 LuaModulePath)"]
        DTE["DT_BattleEffect"]
    end

    subgraph BASE["Base/Core/Unit (跨玩法通用, 零 Gameplay 依赖)"]
        UNIT["ACleanSoftTissueUnit (ActionHandler 委托插座)"]
        ASC["UCleanSoftTissueAbilitySystemComponent"]
        UATTR["UCleanSoftTissueUnitAttributeSet (四维/六维六抗/增减伤)"]
        VIS["UCleanSoftTissueUnitVisualComponent"]
        UNIT --> ASC
        UNIT --> UATTR
        UNIT --> VIS
    end

    subgraph BATTLE["Gameplay/Battle"]
        FLOW["UCleanSoftTissueBattleFlowComponent (NO, 仅同步 Init 调用点)"]
        BCOMP["UCleanSoftTissueBattleComponent (4成员: AbilityHandlesByTag / Flow / Team / UnitTag)"]
        BUFF["UCleanSoftTissueBattleBuffComponent (回合制 ActiveBuffs / RoundStart DoT)"]
        BATTR["UCleanSoftTissueBattleAttributeSet (HP / Shield / Energy / MaxEnergy / Incoming / OnUnitDied)"]
        SUB["UCleanSoftTissueBattleSkillSubsystem (WorldSubsystem, 全局单份 DT_Skill 索引 + 原子效果执行)"]
        GA["UCleanSoftTissueBattleGA 基类 (含 Private UnLua 轻桥) + 6类通用 GA"]
        GE["BattleDamageGE+Exec / BattleHealShieldGE / BattleBuffStatGE"]

        FLOW -- "ExecuteActionByTag(ActionTag)" --> UNIT
        UNIT -. "ActionHandler 委托" .-> BCOMP
        BCOMP -- "GiveAbility / TryActivateAbility / ClearAbility" --> ASC
        BCOMP -- "AddActionQueue / BattleActionFinished" --> FLOW
        BCOMP -- "战中挂卸" --> BATTR
        GA -- "FindBattleUnit / FindBattleUnitsByTag" --> FLOW
        GA -- "读配置 / 派发原子效果" --> SUB
        GA -- "入队 / 完结" --> BCOMP
        SUB --> GE
        SUB --> BUFF
        SUB --> DTS
        SUB --> DTE
        GE --> UATTR
        GE --> BATTR
        BUFF -. "OnBattleRoundChanged" .-> FLOW
    end

    subgraph LUA["Lua (Private 运行期桥接, Public 零依赖)"]
        DISP["Lua/gameplay/battle/skills/dispatcher.lua"]
        SKILLS["Lua/gameplay/battle/skills/*.lua (仅少量特殊技能)"]
        GA -. "UnLua::CallTableFunc (LuaModulePath 非空时)" .-> DISP
        DISP --> SKILLS
    end
```

### 2.2 授技自主入队, 满能大招插队与 Lua 局部覆写时序

```mermaid
sequenceDiagram
    participant Flow as BattleFlowComponent
    participant Unit as ACleanSoftTissueUnit
    participant BComp as BattleComponent
    participant ASC as AbilitySystemComponent
    participant GA as BattleGA (6类通用)
    participant Lua as Lua skills/dispatcher

    Flow->>BComp: InitializeBattleUnit(Team, UnitTag, UnitData, Flow)
    BComp->>ASC: 挂载 BattleAttributeSet + 写入面板与初始 HP/MaxEnergy
    loop 遍历 UnitData.BattleSkillTags
        BComp->>ASC: GiveAbility(按 DT_Skill 解析的 GA 类)
        BComp->>GA: OnBattleAbilityGranted(SkillTag, Flow, BComp)
        alt 普攻 GA
            GA->>BComp: QueueActionBySpeed(SkillTag)
            BComp->>Flow: AddActionQueue(Team, Unit, SkillTag, false, Speed)
        else 大招 GA
            GA->>ASC: 绑定 Energy 属性变化委托
        else 灵宠主动 GA
            GA->>Flow: 订阅 OnBattleRoundChanged
        else 死亡 GA
            GA->>ASC: 绑定 BattleAttributeSet.OnUnitDied
        else 被动 GA
            GA->>ASC: 按 TriggerTiming 订阅 GameplayEvent / 回合 / HP 委托
        end
    end

    Note over Flow,GA: 战斗推进 - 普攻命中充能至满能量
    Flow->>Unit: ExecuteActionByTag(NormalTag)
    Unit->>BComp: TryActivateBattleAbilityByTag(NormalTag)
    BComp->>ASC: TryActivateAbility(NormalHandle)
    ASC->>GA: NormalGA::OnHitFrameReached (充能至 MaxEnergy)
    ASC-->>GA: Energy 属性变化回调 -> UltGA
    GA->>BComp: UltGA::QueueImmediateAction(UltTag)
    BComp->>Flow: AddActionQueue(Team, Unit, UltTag, true, 0)
    GA->>BComp: NormalGA 播完续排普攻并 NotifyActionFinished(NormalTag)
    BComp->>Flow: BattleActionFinished(Team, Unit, NormalTag)

    Note over Flow,Lua: 下一拍 Flow 弹出 UltTag (假设配了 LuaModulePath)
    Flow->>Unit: ExecuteActionByTag(UltTag)
    Unit->>BComp: TryActivateBattleAbilityByTag(UltTag)
    BComp->>ASC: TryActivateAbility(UltHandle)
    ASC->>GA: UltGA::ActivateAbility
    GA->>Lua: DispatchHook(GA, "OnActivate") -> 若未实现则走 C++ 默认清能播动画
    GA->>Lua: DispatchHook(GA, "OnHitFrame") -> 执行 Lua 定制结算
    GA->>BComp: NotifyActionFinished(UltTag)
    BComp->>Flow: BattleActionFinished(Team, Unit, UltTag)
```

---

## 3. 核心类, 接口与表结构设计

### 3.1 双属性集分层

1. **新增 `UCleanSoftTissueUnitAttributeSet`** (`Public/Base/Core/Unit/Component/CleanSoftTissueUnitAttributeSet.h`):
   - 继承 `UAttributeSet`, 由 `ACleanSoftTissueUnit` 构造函数通过 `CreateDefaultSubobject` 创建, 零 `Gameplay/` 依赖.
   - 属性成员:
     - 基础四维: `Attack`, `Defense`, `MaxHP`, `Speed`
     - 六维六抗 (万分比): `Crit`, `Combo`, `Dodge`, `Counter`, `Stun`, `LifeSteal`, `AntiCrit`, `AntiCombo`, `AntiDodge`, `AntiCounter`, `AntiStun`, `AntiLifeSteal`
     - 修正项 (万分比): `CritDamageBonus`, `CritDamageReduction`, `FinalDamageBonus`, `FinalDamageReduction`, `PetDamageBonus`, `PetDamageReduction`, `HealBonus`
   - `ACleanSoftTissueUnit` 新增只读接口 `GetUnitAttributeSet() const`.
2. **精简 `UCleanSoftTissueBattleAttributeSet`** (`Public/Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h`):
   - 仅保留战中动态资源与结算入口: `HP`, `Shield`, `Energy`, `MaxEnergy`, `IncomingDamage`, `IncomingHeal`, 以及 `OnUnitDied`, `OnDamageResolved`, `OnHealResolved`.
   - `PreAttributeChange` 与 `PostGameplayEffectExecute` 钳制 `HP` 时, 通过 `GetOwningAbilitySystemComponent()->GetNumericAttribute(UCleanSoftTissueUnitAttributeSet::GetMaxHPAttribute())` 读取上限.
   - `UCleanSoftTissueBattleDamageExec` 从 `UCleanSoftTissueUnitAttributeSet` 捕获攻防与乘区属性, 输出至 `UCleanSoftTissueBattleAttributeSet::IncomingDamage`.

### 3.2 输入结构 `FBattleUnitData`

文件: `Public/Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h` (节点 `cls_FBattleUnitData`, 当前 `NO`):

```cpp
//单个参战单位输入(主角, 怪物, 灵宠共用)
USTRUCT(BlueprintType)
struct FBattleUnitData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName UnitName; //单位显示名
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FBattleAttributeValues Attributes; //单位属性
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle", meta = (Categories = "Battle.Skill,Battle.Action"))
	TArray<FGameplayTag> BattleSkillTags; //本局该单位持有的全部战斗GA标签(普攻/大招/反击/死亡/灵宠/被动统一入池)
};
```

### 3.3 极简 `UCleanSoftTissueBattleComponent`

文件: `Public/Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h` (`YES`):

- **私有成员 (严格 4 项)**:
  - `TMap<FGameplayTag, FGameplayAbilitySpecHandle> BattleAbilityHandlesByTag;`
  - `TWeakObjectPtr<UCleanSoftTissueBattleFlowComponent> BattleFlowComponent;`
  - `EBattleTeam BattleTeam = EBattleTeam::Invalid;`
  - `FGameplayTag UnitTag;`
- **公开接口 (全部围绕 ASC 扩展与 Flow 交互)**:
  - `bool InitializeBattleUnit(EBattleTeam InBattleTeam, const FGameplayTag& InUnitTag, const FBattleUnitData& InUnitData, UCleanSoftTissueBattleFlowComponent* InBattleFlowComponent);`
  - `bool GrantBattleAbility(const FGameplayTag& SkillTag);`
  - `void ClearBattleAbilities();`
  - `bool HasBattleAbility(const FGameplayTag& SkillTag) const;`
  - `bool TryActivateBattleAbilityByTag(const FGameplayTag& ActionTag);` (`UFUNCTION(BlueprintCallable)`)
  - `bool QueueActionBySpeed(const FGameplayTag& ActionTag);` (`UFUNCTION(BlueprintCallable)`, 从宿主 ASC 读当前 `Speed` 并转发 `Flow->AddActionQueue(..., false, Speed)`)
  - `bool QueueImmediateAction(const FGameplayTag& ActionTag);` (`UFUNCTION(BlueprintCallable)`, 转发 `Flow->AddActionQueue(..., true, 0.0f)`)
  - `void NotifyActionFinished(const FGameplayTag& ActionTag);` (`UFUNCTION(BlueprintCallable)`, 转发 `Flow->BattleActionFinished`)
  - 只读查询 (`UFUNCTION(BlueprintPure)`): `GetOwnerUnit()`, `GetAbilitySystemComponent()`, `GetBattleFlowComponent()`, `GetBattleTeam()`, `GetUnitTag()`.
- **生命周期清理 (`EndPlay`)**:
  - 解绑 `OwnerUnit->ClearActionHandler()`, 卸载 `BattleAbilityHandlesByTag` 中所有战斗 GA, 从宿主 `ASC` 移除 `UCleanSoftTissueBattleAttributeSet` (若仍存在).

### 3.4 独立轻量组件 `UCleanSoftTissueBattleBuffComponent`

文件: `Public/Gameplay/Battle/Framework/Component/CleanSoftTissueBattleBuffComponent.h` (新增):

- 仅挂在参战单位上 (在 `BattleComponent::InitializeBattleUnit` 时按需挂载至 `OwnerUnit`), 接管原 `BattleComponent` 中 350 行 Buff 代码:
  - `Initialize(UCleanSoftTissueBattleFlowComponent* InFlowComponent)` -> 订阅 `OnBattleRoundChanged`, 回合推进 (`NewRound > 1`) 时自主执行 `RoundStart` Buff 递减与 DoT 结算.
  - `ApplyBuff`, `RemoveBuff`, `FindBuff`, `AdvanceBuffTimers`, `ConsumeStateBuff`, `HasStateTag`, `ClearBattleBuffs`.
  - `EndPlay` 解绑 Flow 回合委托并卸载全部 `Infinite GE`.

### 3.5 全局单份 `UCleanSoftTissueBattleSkillSubsystem` (`UWorldSubsystem`)

文件: `Public/Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillSubsystem.h` (新增, 替代原每单位实例化的 `UCleanSoftTissueBattleSkillExecutor`):

- `UWorldSubsystem` 同时支持真实游戏世界与无 `GameInstance` 的无头测试世界 (`UWorld::CreateWorld`).
- 持有全 World 唯一的 `SkillTable` 与 `TMap<FGameplayTag, const FSkillConfigRow*> SkillRowByTag` (`O(1)` 查表, 保留 `SetTestSkillTableOverride` 供无头测试注入).
- 职责:
  - 按 `SkillTag` 查找 `FSkillConfigRow` 与解析默认 GA 类 (`ResolveAbilityClassForSkill`).
  - 执行单段命中判定 (`ResolveHitByTag`), 原子效果数组 (`ExecuteSkillByTag`), DoT (`ApplyDotInstance`), 连击/反击掷点 (`RollCombo / RollCounter`), 普攻/受击充能 (`ChargeAttackerEnergy / ChargeTargetEnergy`), 以及通用资源 GE 施加 (`ApplyResourceChange`).
  - 命中/暴击/闪避/受击时通过 GAS 原生 `ASC->HandleGameplayEvent(EventTag, &EventData)` 广播战斗事件, 由各单位已授予的被动 GA 自动响应.
  - `TriggerCountByUnitAndSkill` 按 `(TWeakObjectPtr<ACleanSoftTissueUnit>, FGameplayTag)` 记账, 战斗开始时随 `OnBattleStarted` 自动复位.

### 3.6 单表 `DT_Skill` (`FSkillConfigRow`) 与 6 类统一 GA

1. `EBattleSkillCategory` 补齐 6 类 (让反击与死亡也成为标准配置行):
   - `NormalAttack`, `ActiveUlt`, `Counter`, `Death`, `PetActive`, `PassiveTrigger`.
2. `FSkillConfigRow` (`Public/Gameplay/CleanSoftTissueConfigRows.h`):
   - 主键: DataTable RowName 与 `SkillTag` 一致 (均以 `FGameplayTag` 索引).
   - 新增字段: `UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Lua") FString LuaModulePath;` (例: `"gameplay.battle.skills.phoenix_ult"`, 留空表示纯 C++ 配置执行).
   - 保留 `AbilityClass` (可选显式覆盖), `Category`, `TriggerTiming`, `EnergyCost`, `CooldownRounds`, `MaxTriggerCount`, `AnimationSlot`, `DamageMultiplierBps`, 特效 ID 与 `AtomicEffects`.
3. **6 类通用 GA** (目标查询统一通过 `FlowComponent->FindBattleUnit / FindBattleUnitsByTag` 取代旧对等引用):
   - `UCleanSoftTissueBattleAttackGA`: 承载 `NormalAttack` 与 `Counter`. 若自身是普攻 (`!IsCounter`), `OnBattleAbilityGranted` 按 `Speed` 自主入队; 播完处理连击, 触发目标反击 (仅当目标 `HasBattleAbility(CounterTag)` 时插队) 并续排自身普攻.
   - `UCleanSoftTissueBattleActiveSkillGA`: 承载 `ActiveUlt`. `OnBattleAbilityGranted` 绑定宿主 `ASC->GetGameplayAttributeValueChangeDelegate(Energy)`, 当 `Energy >= MaxEnergy` 且存活时自主调 `QueueImmediateAction(InstanceActionTag)`. 激活时清零能量, 打击帧执行配置/Lua 结算, 结束只调 `FinishBattleAction` (不重排普攻).
   - `UCleanSoftTissueBattlePetActionGA`: 承载 `PetActive`. `OnBattleAbilityGranted` 订阅 `Flow->OnBattleRoundChanged`, 满足 `CooldownRounds > 0 && NewRound % CooldownRounds == 0` 时自主 `QueueImmediateAction(InstanceActionTag)`. 伤害缩放实时读取同阵营主角 (`Flow->FindBattleUnit(Myself/Enemy.Character)`) 当前攻击力.
   - `UCleanSoftTissueBattleDeathGA`: 承载 `Death`. `OnBattleAbilityGranted` 绑定宿主 `BattleAttributeSet->OnUnitDied`, 死亡时自主 `QueueImmediateAction(InstanceActionTag)`. 激活时播死亡动画并调用 `Flow->TryStopBattle(TEXT("UnitDied"), EndReason, OppositeTeam)`.
   - **新增 `UCleanSoftTissueBattlePassiveGA`**: 承载 `PassiveTrigger`. `OnBattleAbilityGranted` 按表行 `TriggerTiming` 自主订阅对应时机 (`OnBattleStart` -> `Flow->OnBattleStarted`, `OnRoundStart` -> `Flow->OnBattleRoundChanged`, `OnBeforeAttack / OnHit / OnCrit / OnDodge / OnDamaged` -> GAS 原生 `ASC->AddGameplayEventTagContainerDelegate`, `OnHpBelowThreshold` -> `ASC` `HP` 属性变更委托), 触发时直接执行配置原子效果或 Lua 定制钩子, 不占用行动队列.
   - *(注: 所有 GA 在 `OnRemoveAbility` / 清理时必须严格解绑各自注册的委托与属性监听, 杜绝悬空回调.)*

### 3.7 `UCleanSoftTissueBattleGA` UnLua 轻桥契约 (方案 3)

- `UCleanSoftTissueBattleGA` 仅在 `Private/.../CleanSoftTissueBattleGA.cpp` 内 `#include "UnLua.h"`, `Public/` 头文件零 UnLua 依赖.
- 暴露一组 `UFUNCTION(BlueprintCallable / BlueprintPure)` 供 Lua 脚本安全操作 GA:
  - 查询: `GetSkillTag()`, `GetOwnerUnit()`, `GetBattleComponent()`, `GetBattleFlowComponent()`, `GetTargetUnit()`, `GetSkillSubsystem()`
  - 操作: `BeginActionAnimation(Slot)`, `ExecuteConfiguredAtomicEffects()`, `QueueActionBySpeed(Tag)`, `QueueImmediateAction(Tag)`, `FinishBattleAction(bWasCancelled)`, `TrySkipByStun(bRequeue, RequeueTag)`, `TickOwnerActionBuffs()`
- 5 个标准化可覆写钩子 (未配置 `LuaModulePath` 或 Lua 模块未定义该钩子时返回 `false`, 自动执行 C++ 默认逻辑):
  1. `OnGranted(GA)`
  2. `OnActivate(GA)`
  3. `OnHitFrame(GA)`
  4. `OnAnimComplete(GA)`
  5. `OnEnd(GA, bWasCancelled)`
- Lua 分发器 `Source/CleanSoftTissue/Lua/gameplay/battle/skills/dispatcher.lua`:
  - 按 `GA` 对象键维护每实例 Lua 状态表 (`WeakKey` 或 `OnEnd` / `OnRemoved` 显式回收), 同一技能类授予给敌我双方时实例状态彻底隔离.
  - 特殊技能脚本示例 (`Lua/gameplay/battle/skills/example_special.lua`):
    ```lua
    local M = {}
    --只覆写命中帧逻辑, 动画/眩晕/充能/入队全部自动复用C++基类默认流程
    function M:OnHitFrame(ga)
        ga:ExecuteConfiguredAtomicEffects()
        --追加自定义特殊机制
        return true
    end
    return M
    ```

---

## 4. 精确权限门清单 (`Docs/Architecture/prototype_permissions.yaml`)

> 按 `AGENTS.md` 硬规则: `NO` 节点与未登记的新增源文件绝对禁止写入. 以下列出本次重构涉及的全部节点与状态, **必须先完成权限切换与新增登记并复读生效后才能改写代码**.

### 4.1 需临时解锁的已有 `NO` 节点 (2 个)

| 节点键 | 对应文件 (相对 `Game/Source/CleanSoftTissue/`) | 当前权限 | 最小改动范围 | 完成后处理 |
| --- | --- | --- | --- | --- |
| `cls_FBattleUnitData` | `Public/Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h` | **`NO`** | 新增 `TArray<FGameplayTag> BattleSkillTags` 字段 | 询问恢复 `NO` |
| `cls_UCleanSoftTissueBattleFlowComponent` | `Private/Gameplay/Battle/CleanSoftTissueBattleFlowComponent.cpp` | **`NO`** | 仅更新 `SpawnBattleUnits` (约第 503 行) 对 `BattleComponent->InitializeBattleUnit(BattleTeam, UnitTag, UnitData, this)` 的调用传参, 不改队列与核心流程逻辑 | 询问恢复 `NO` |

### 4.2 需先在 `prototype_permissions.yaml` 登记的新增节点 (5 个)

| 拟登记节点键 | 拟新增文件 (相对 `Game/Source/CleanSoftTissue/`) | 所属层 | 建议权限 | 说明 |
| --- | --- | --- | --- | --- |
| `cls_UCleanSoftTissueUnitAttributeSet` | `Public/Base/Core/Unit/Component/CleanSoftTissueUnitAttributeSet.h`<br>`Private/Base/Core/Unit/Component/CleanSoftTissueUnitAttributeSet.cpp` | `Base/` (按规则默认 `NO`) | 实施期临时 `YES`, 收工询问恢复 `NO` | 跨玩法 Unit 面板属性集 |
| `cls_UCleanSoftTissueBattleBuffComponent` | `Public/Gameplay/Battle/Framework/Component/CleanSoftTissueBattleBuffComponent.h`<br>`Private/Gameplay/Battle/Framework/Component/CleanSoftTissueBattleBuffComponent.cpp` | `Gameplay/Battle/` | `YES` | 独立回合制 Buff/DoT 记账组件 |
| `cls_UCleanSoftTissueBattleSkillSubsystem` | `Public/Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillSubsystem.h`<br>`Private/Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillSubsystem.cpp` | `Gameplay/Battle/` | `YES` | 全局单份 `DT_Skill` 缓存与原子效果执行子系统 (替代原每单位 `SkillExecutor`) |
| `cls_UCleanSoftTissueBattlePassiveGA` | `Public/Gameplay/Battle/Abilities/CleanSoftTissueBattlePassiveGA.h`<br>`Private/Gameplay/Battle/Abilities/CleanSoftTissueBattlePassiveGA.cpp` | `Gameplay/Battle/` | `YES` | 被动触发通用 GA (事件/回合/血线自驱动) |
| `lua_Lua_gameplay_battle_skills_dispatcher_lua` | `Lua/gameplay/battle/skills/dispatcher.lua` | `Lua/` | `YES` | 战斗 GA Lua 定制钩子分发器 |

### 4.3 已为 `YES` 权限的同步修改文件

- `Public/Base/Core/Unit/CleanSoftTissueUnit.h/.cpp` (`cls_ACleanSoftTissueUnit`: 挂载默认 `UCleanSoftTissueUnitAttributeSet`)
- `Public/Gameplay/CleanSoftTissueConfigRows.h` (`cls_FSkillConfigRow`: 新增 `LuaModulePath`)
- `Public/Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillTypes.h` (`enum_EBattleSkillCategory`: 补齐 `Counter` / `Death`)
- `Public/Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h/.cpp` (`ns_CleanSoftTissueBattleGameplayTags`: 补齐战斗 `GameplayEvent` 原生 Tag, 如 `Battle.Event.OnBeforeAttack / OnHit / OnCrit / OnDodge / OnDamaged`)
- `Public/Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h/.cpp` (`cls_UCleanSoftTissueBattleAttributeSet`: 精简为纯战中动态资源)
- `Private/Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleDamageExec.cpp` (`cls_UCleanSoftTissueBattleDamageExec`: 面板捕获改指向 `UCleanSoftTissueUnitAttributeSet`)
- `Public/Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h/.cpp` (`cls_UCleanSoftTissueBattleComponent`: 瘦身至 4 成员)
- `Public/Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h/.cpp` (`cls_UCleanSoftTissueBattleGA`: 接入 `OnBattleAbilityGranted`, `Flow` 目标查询与 `Private` UnLua 轻桥)
- `Public/Gameplay/Battle/Abilities/CleanSoftTissueBattleAttackGA.h/.cpp`, `CleanSoftTissueBattleActiveSkillGA.h/.cpp`, `CleanSoftTissueBattlePetActionGA.h/.cpp`, `CleanSoftTissueBattleDeathGA.h/.cpp` (各自自主入队与事件解绑)
- `Public/Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillExecutor.h/.cpp` (迁移至 `SkillSubsystem` 后清理退役)
- `Private/Z_Tests/CleanSoftTissueBattleFlowTests.cpp`, `CleanSoftTissueBattleSkillExecutorTests.cpp` (取消外层注释, 适配新 `FBattleUnitData.BattleSkillTags` 并补充大招自主插队, 被动 GA, Lua 钩子覆写测试)
- `Game/Config/DefaultGameplayTags.ini`, `Game/Config/Csv/DT_Skill_Import.csv` (补齐 `Battle.Action.Counter`, `Battle.Action.Death` 行与事件 Tag)

### 4.4 严禁触碰清单

- `Game/Plugins/` 下任何文件 (包含 UnLua 与 Spine 插件).
- `ACleanSoftTissueScenarioBattle` (`NO`), `FBattleActionQueueEntry` (`NO`), `Base/Support/` 下所有 `NO` 节点.
- `Base/` 下任何文件严禁 `#include "Gameplay/..."`.

---

## 5. 分期实施蓝图

1. **Phase 0 - 权限门切换与复读**: 按第 4 节清单获批并更新 `prototype_permissions.yaml`, 列出 diff 并复读确认.
2. **Phase 1 - 双属性集与 Unit 基础层**: 新建 `UCleanSoftTissueUnitAttributeSet` 并挂入 `ACleanSoftTissueUnit`; 精简 `UCleanSoftTissueBattleAttributeSet`; 更新 `BattleDamageExec` 捕获源.
3. **Phase 2 - 全局技能子系统与独立 Buff 组件**: 新建 `UCleanSoftTissueBattleSkillSubsystem` (`UWorldSubsystem`) 与 `UCleanSoftTissueBattleBuffComponent`, 补齐 `FSkillConfigRow::LuaModulePath`, `EBattleSkillCategory` 与战斗 `GameplayEvent` Tag, 退役旧每单位 `SkillExecutor`.
4. **Phase 3 - `BattleComponent` 极简重构与 6 类 GA 自驱动**: 为 `FBattleUnitData` 加 `BattleSkillTags`; 重写 4 成员 `BattleComponent`; 改造 Attack / ActiveSkill / PetAction / Death GA 并新增 Passive GA, 实现初始化自主入队/订阅与 `OnRemoveAbility` 完整解绑; 同步 `BattleFlowComponent::SpawnBattleUnits` 调用点.
5. **Phase 4 - `BattleGA` UnLua 轻桥与数据表更新**: 在 `CleanSoftTissueBattleGA.cpp` 接入 `UnLua::FLuaEnv` + `UnLua::CallTableFunc` 轻桥; 新建 `Lua/gameplay/battle/skills/dispatcher.lua` 与示例验证脚本; 同步 `DT_Skill_Import.csv` 与 `DefaultGameplayTags.ini` 并重导 `DT_Skill`.
6. **Phase 5 - 自动化测试, 编译与收工治理**: 恢复并扩充自动化测试 (`CleanSoftTissue.Battle.*`); 执行 `Tools\build.bat` (`CleanSoftTissueEditor Win64 DebugGame`) 0 error 编译与全量测试通过; 运行 `python Docs/Architecture/architecture_board.py` 验证零越层与解耦指标; 跑 `Tools\check_machine.ps1`; 生成全仓库合规清单并询问回收临时解锁权限.

---

## 6. 验收标准

1. **架构指标**:
   - `UCleanSoftTissueBattleComponent` 成员变量严格收敛至 `<= 4` 项, 不含 `AttributeSet`, `ActiveBuffs`, `SkillExecutor`, 4 个对等引用与任何硬编码角色/灵宠槽位字段.
   - `ArchitectureBoard.html` 越层依赖 (`Base -> Gameplay/Editor/Lua`) = `0`, `Public/` 下零 `#include` UnLua 头文件.
   - 全技能 (含普攻, 大招, 反击, 死亡, 灵宠, 被动与 Lua 定制技能) 均可通过单一 `DT_Skill` 以 `FGameplayTag` 为主键查得.
2. **构建与测试**:
   - `Tools\build.bat` (`DebugGame Editor + Win64`) 编译 0 errors.
   - `Tools\run_tests.bat` 运行 `CleanSoftTissue.Battle` 全部用例通过, 覆盖: 普攻自主入队与连击/反击, 满能量大招自主插队且零 `BattleActionFinished Error`, 灵宠间隔插队且无死亡/反击 Tag, 死亡 GA 结算胜负, 被动 GA 事件触发, Lua 局部钩子覆写与无头环境回退.
3. **治理合规**:
   - 新增/改动文件 100% 符合 `AGENTS.md` 书写规范 (ASCII 标点, `//` 无空格注释, 相对 `Public/` 根完整 include, 仅用 `print`/`print_dev`).
   - `Tools\check_machine.ps1` 全 PASS, `git status --short` 权限合规清单无越权项, 询问回收 `NO` 权限.
