# Plan: Unit ASC 瘦身, 灵宠互依拆除与战斗流程解耦

> 制定时间: 2026-11-26.
> 目标读者: 接手实施本重构的 AI 开发代理.
> 规范依据: `AGENTS.md` 与 `Game/CleanSoftTissue/Docs/Architecture/prototype_permissions.yaml`.

## 1. 重构目标与最终架构边界

本次重构将以下 4 项架构结论一次性落地, 消除冗余索引, 消除 Base 层双向依赖, 并把战斗流程与底层 ASC 彻底解耦:

1. **拆除 Base 层的角色-灵宠双向引用**:
   - 删除 `ACleanSoftTissueCharacter` 中的 `CompanionPet` 与 `ACleanSoftTissuePet` 中的 `OwnerCharacter`, 消除架构看板中 `ACleanSoftTissueCharacter <-> ACleanSoftTissuePet` 的双向依赖.
2. **Base 层 `UCleanSoftTissueAbilitySystemComponent` 回归极简属性/GE 叠加器**:
   - 明确约定非战斗玩法 (洞府展示等) 不激活 GA, 只在 `Unit` 持有的通用 ASC 上叠加等级/境界/装备等源头 GE 并读取面板属性.
   - 从 `UCleanSoftTissueAbilitySystemComponent` 移除 `AbilityHandlesByTag` 及 `GiveAbilityWithTag` / `TryActivateAbilityByTag` / `FindAbilityHandleByTag` / `RemoveAbilityByTag` / `ClearAbilities`, 保留 `GetAttributeValue`.
3. **`UCleanSoftTissueBattleComponent` 作为战斗侧 ASC 补充包 (不拆类)**:
   - 不拆分 `CharacterBattleComponent` / `PetBattleComponent`; 主角与灵宠共用 `UCleanSoftTissueBattleComponent`, 差异由显式规则字段 `bTriggersBattleSettlementOnDeath` 表达, 移除 `OwnerUnit->IsA<ACleanSoftTissueCharacter>()`.
   - 接管战斗 GA 的 `TMap<FGameplayTag, FGameplayAbilitySpecHandle> BattleAbilityHandlesByTag` (直接替换原 `TSet<FGameplayTag> GrantedBattleAbilityTags`, 消除重复容器), 并提供 `TryActivateBattleAbilityByTag`.
   - 内部直接调用宿主 ASC 原生 `GiveAbility` / `TryActivateAbility` / `CancelAbilityHandle` / `ClearAbility`.
4. **`UCleanSoftTissueBattleFlowComponent` 只管流程调度与阵营单位真源, 彻底不碰 ASC**:
   - 移除 `#include "Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.h"`.
   - 为避免 `Base/Core/Unit` 反向依赖 `Gameplay/Battle`, 在 `ACleanSoftTissueUnit` 上增加通用的单播动作执行委托插座 (`ExecuteActionByTag` / `SetActionHandler` / `ClearActionHandler`).
   - `UCleanSoftTissueBattleComponent` 初始化时将 `TryActivateBattleAbilityByTag` 绑定到宿主 `Unit` 的委托插座 (`EndPlay` 时解绑).
   - `UCleanSoftTissueBattleFlowComponent::ExecuteNextActionQueue` 只向当前行动的 `BattleUnit` 传入 `ActionTag` (`BattleUnit->ExecuteActionByTag(ActionTag)`), 执行期既不直接碰 ASC, 也不直接调 `BattleComponent`, 更不施加任何 GE.
   - 在 `UCleanSoftTissueBattleFlowComponent` 上补充只读阵营单位查询接口 (`GetTeamCharacter` / `GetTeamPet` / `GetTeamUnits`), 由 GA 直接向流程组件查询己方或敌方目标, 并同步清理 `UCleanSoftTissueBattleComponent` 中冗余的 `EnemyCharacterUnit` 弱引用, 让 `BattleFlowComponent::BattleUnits` 成为全场单位关系的唯一真源.

### 目标依赖关系示意

```text
[洞府 / 默认玩法]
  ACleanSoftTissueUnit (Base/Core/Unit)
    -> UCleanSoftTissueAbilitySystemComponent (纯 GE 属性叠加器 & 属性读取)

[战斗玩法]
  UCleanSoftTissueBattleFlowComponent (纯流程排程 + BattleUnits 唯一真源, 零 ASC 依赖)
    |--(出手段: 仅传 FGameplayTag)--> ACleanSoftTissueUnit::ExecuteActionByTag(ActionTag)
    |                                   --(通用委托回调, Base 不认识 Battle)--> UCleanSoftTissueBattleComponent::TryActivateBattleAbilityByTag
    |                                                                             -> 宿主 Unit 的 ASC::TryActivateAbility(Handle)
    |--(生成挂载 & 血量快照)---------> UCleanSoftTissueBattleComponent (战斗 GA 句柄表, 战斗属性集, 结算权规则)
    <--(只读查询己方/敌方角色与宠物)-- UCleanSoftTissueBattleGA / UCleanSoftTissueBattleAttackGA
```

## 2. 权限门与修改边界 (动手前必检)

> 用户已明确口头通过本次两步重构的全部权限, 但按 `AGENTS.md` 批准协议, 执行代理在写代码前必须先确认 `prototype_permissions.yaml` 中 `cls_UCleanSoftTissueBattleFlowComponent` 已切换为 `YES` 并复读生效; 任务结束时必须询问用户是否将其恢复为 `NO`.

| 待改文件 (均相对 `Game/CleanSoftTissue/Source/CleanSoftTissue/`) | 节点键 | 当前 YAML 权限 | 本次操作要求 |
|---|---|---|---|
| `Public/Base/Core/Unit/Character/CleanSoftTissueCharacter.h`<br>`Private/Base/Core/Unit/Character/CleanSoftTissueCharacter.cpp` | `cls_ACleanSoftTissueCharacter` | `YES` | 删除 `CompanionPet` 成员与存取函数 |
| `Public/Base/Core/Unit/Pet/CleanSoftTissuePet.h`<br>`Private/Base/Core/Unit/Pet/CleanSoftTissuePet.cpp` | `cls_ACleanSoftTissuePet` | `YES` | 删除 `OwnerCharacter` 成员与存取函数, 去掉对 Character 头文件的依赖 |
| `Public/Base/Core/Unit/CleanSoftTissueUnit.h`<br>`Private/Base/Core/Unit/CleanSoftTissueUnit.cpp` | `cls_ACleanSoftTissueUnit` | `YES` | 新增 `FCleanSoftTissueUnitActionHandler` 委托与 `ExecuteActionByTag` / `SetActionHandler` / `ClearActionHandler` |
| `Public/Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.h`<br>`Private/Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.cpp` | `cls_UCleanSoftTissueAbilitySystemComponent` | `YES` | 移出 `AbilityHandlesByTag` 与 5 个按 Tag 管理技能的方法, 保留 `GetAttributeValue` |
| `Public/Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h`<br>`Private/Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.cpp` | `cls_UCleanSoftTissueBattleComponent` | `YES` | 接管 `BattleAbilityHandlesByTag` 与 `TryActivateBattleAbilityByTag`, 绑定/解绑宿主委托, 改用显式结算权布尔, 删除 `EnemyCharacterUnit` |
| `Public/Gameplay/Battle/Abilities/CleanSoftTissueBattleAttackGA.h` (无需改)<br>`Private/Gameplay/Battle/Abilities/CleanSoftTissueBattleAttackGA.cpp` | `cls_UCleanSoftTissueBattleAttackGA` | `YES` | 攻击目标改从 `BattleFlowComponent->GetTeamCharacter(GetOppositeFaction(...))` 查询 |
| `Public/Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h`<br>`Private/Gameplay/Battle/CleanSoftTissueBattleFlowComponent.cpp` | `cls_UCleanSoftTissueBattleFlowComponent` | `NO` -> **本次临时 `YES`** | 移除 ASC 依赖, 出手改调 `BattleUnit->ExecuteActionByTag(ActionTag)`, 新增只读阵营单位查询接口, 同步 `InitializeBattleUnit` 调用 |
| `Private/Z_Tests/CleanSoftTissueBattleFlowTests.cpp` | `file_Private_Z_Tests_CleanSoftTissueBattleFlowTests_cpp` | `YES` | (可选补测) 增加委托分发与阵营单位查询断言 |

### 严禁改动清单

- 不得修改 `FBattleActionQueueEntry` 与 `FBattleUnitGroup` 结构体定义 (均为 `NO`).
- 不得修改 `ACleanSoftTissueScenarioBattle` (权限 `NO`).
- 不得修改 `Game/CleanSoftTissue/Plugins/` 下任何文件.
- 不得修改 `Base/Support/` 下任何 `NO` 节点.
- 不得让 `Base/` 下任何文件 `#include` `Gameplay/` 目录下的头文件.

## 3. 分步实施细则

### Step 0: 权限切换与复读确认

1. 检查 `Game/CleanSoftTissue/Docs/Architecture/prototype_permissions.yaml`.
2. 若 `cls_UCleanSoftTissueBattleFlowComponent` 仍为 `NO`, 将其改为 `YES` (注明本次任务临时放行), 列出 diff, 并重新读取 `prototype_permissions.yaml` 确认已生效后再改源码.

### Step 1: 拆除 Base 层 Character 与 Pet 的双向引用

1. `Public/Base/Core/Unit/Character/CleanSoftTissueCharacter.h`:
   - 删除前置声明 `class ACleanSoftTissuePet;`.
   - 删除 `SetCompanionPet`, `GetCompanionPet` 与成员变量 `CompanionPet`.
   - 更新类注释 (不再提及挂载随行灵宠弱引用).
2. `Private/Base/Core/Unit/Character/CleanSoftTissueCharacter.cpp`:
   - 删除 `#include "Base/Core/Unit/Pet/CleanSoftTissuePet.h"`.
   - 删除 `SetCompanionPet` 与 `GetCompanionPet` 实现, 仅保留构造函数.
3. `Public/Base/Core/Unit/Pet/CleanSoftTissuePet.h`:
   - 删除前置声明 `class ACleanSoftTissueCharacter;`.
   - 删除 `SetOwnerCharacter`, `GetOwnerCharacter` 与成员变量 `OwnerCharacter`.
   - `GetDefaultFacing()` 覆写可保留 (直接返回 `ECleanSoftTissueUnitFacing::Right`, 注释写明灵宠默认朝右, 具体站位朝向由所在玩法显式调用 `SetFacing` 设置), 或直接继承基类 `ACleanSoftTissueUnit::GetDefaultFacing()` (若删除覆写, 同步删除 `.cpp` 中对应定义).
4. `Private/Base/Core/Unit/Pet/CleanSoftTissuePet.cpp`:
   - 删除 `#include "Base/Core/Unit/Character/CleanSoftTissueCharacter.h"` 与 `#include "Base/Core/Unit/Component/CleanSoftTissueUnitVisualComponent.h"` (若不再使用).
   - 删除 `SetOwnerCharacter` 与 `GetOwnerCharacter` 实现.

### Step 2: 在 `ACleanSoftTissueUnit` 上增加 Base 层通用动作执行委托插座

1. `Public/Base/Core/Unit/CleanSoftTissueUnit.h`:
   - 在类前声明单播委托 (无 Gameplay 依赖):
     ```cpp
     //通用单位按GameplayTag执行动作的委托, 由具体玩法组件按需绑定以保持Base层与玩法层单向解耦
     DECLARE_DELEGATE_RetVal_OneParam(bool, FCleanSoftTissueUnitActionHandler, const FGameplayTag&);
     ```
   - 在 `public:` 下新增接口:
     ```cpp
     bool ExecuteActionByTag(const FGameplayTag& ActionTag); //按标签转发执行当前玩法绑定的单位动作, 未绑定或执行失败返回false
     void SetActionHandler(FCleanSoftTissueUnitActionHandler InActionHandler); //绑定当前玩法的动作执行回调
     void ClearActionHandler(); //解绑当前玩法的动作执行回调
     ```
   - 在 `private:` (或 `protected:`) 新增成员:
     ```cpp
     FCleanSoftTissueUnitActionHandler ActionHandler; //当前挂载玩法绑定的动作执行委托
     ```
2. `Private/Base/Core/Unit/CleanSoftTissueUnit.cpp`:
   - 实现 `ExecuteActionByTag`:
     ```cpp
     //将行动标签转发给当前玩法绑定的执行回调, Base层不直接依赖任何玩法组件
     bool ACleanSoftTissueUnit::ExecuteActionByTag(const FGameplayTag& ActionTag)
     {
     	if (!ActionTag.IsValid() || !ActionHandler.IsBound())
     	{
     		print_dev(Core, Warning, TEXT("ACleanSoftTissueUnit::ExecuteActionByTag unbound handler or invalid tag unit=%s tag=%s"),
     			*UnitDisplayName, *ActionTag.ToString());
     		return false;
     	}
     	return ActionHandler.Execute(ActionTag);
     }
     ```
   - 实现 `SetActionHandler` (`ActionHandler = MoveTemp(InActionHandler);`) 与 `ClearActionHandler` (`ActionHandler.Unbind();`).
   - 确保 `CleanSoftTissueUnit.h` 与 `CleanSoftTissueUnit.cpp` **绝对不 `#include` 任何 `Gameplay/` 头文件**.

### Step 3: 瘦身 `UCleanSoftTissueAbilitySystemComponent` 为纯属性/GE 叠加插座

1. `Public/Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.h`:
   - 删除 `GiveAbilityWithTag`, `TryActivateAbilityByTag`, `FindAbilityHandleByTag`, `RemoveAbilityByTag`, `ClearAbilities` 与私有成员 `AbilityHandlesByTag`.
   - 删除不再使用的 `#include "GameplayTagContainer.h"` (若头文件中不再引用 `FGameplayTag`).
   - 保留 `GetAttributeValue(const FGameplayAttribute& Attribute) const`, 更新类注释写明其作为跨玩法通用 GAS 插座与属性 GE 叠加器职责.
2. `Private/Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.cpp`:
   - 删除上述 5 个方法实现以及不再使用的 `#include "Abilities/GameplayAbility.h"`, `#include "Base/Support/Log/CleanSoftTissueLog.h"`.
   - 仅保留 `GetAttributeValue` 实现.

### Step 4: 在 `UCleanSoftTissueBattleComponent` 接管战斗 GA 句柄表, 委托绑定与显式结算权

1. `Public/Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h`:
   - 新增 `#include "GameplayAbilitySpecHandle.h"` (供 `TMap<FGameplayTag, FGameplayAbilitySpecHandle>` 使用).
   - 调整 `InitializeBattleUnit` 签名 (移除 `InEnemyCharacterUnit`, 新增显式结算权参数 `bInTriggersBattleSettlementOnDeath`):
     ```cpp
     //初始化战斗阵营, 属性, 战斗技能, 外观, 结算权与初始普攻入队
     bool InitializeBattleUnit(EBattleTeam Faction, const FBattleTeamData& SideInput,
     	UCleanSoftTissueBattleFlowComponent* InBattleFlowComponent,
     	const TArray<TSubclassOf<UCleanSoftTissueBattleGA>>& InDefaultBattleAbilities,
     	bool bInTriggersBattleSettlementOnDeath = true);
     ```
   - 新增按实例标签 `O(1)` 激活战斗技能接口:
     ```cpp
     //通过战斗技能标签索引以O(1)查找并激活已授予的战斗GA
     bool TryActivateBattleAbilityByTag(const FGameplayTag& ActionTag);
     ```
   - 删除 `SetEnemyCharacterUnit`, `GetEnemyCharacterUnit` 与私有成员 `EnemyCharacterUnit`.
   - 将私有成员 `TSet<FGameplayTag> GrantedBattleAbilityTags;` 替换为:
     ```cpp
     TMap<FGameplayTag, FGameplayAbilitySpecHandle> BattleAbilityHandlesByTag; //战斗行动标签到GA句柄的O(1)索引
     bool bTriggersBattleSettlementOnDeath = true; //该单位死亡时是否触发整场战斗胜负结算(主角true, 灵宠false)
     ```
2. `Private/Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.cpp`:
   - 删除 `#include "Base/Core/Unit/Character/CleanSoftTissueCharacter.h"` (彻底只依赖 `CleanSoftTissueUnit.h`).
   - 在 `EndPlay`:
     - 解绑 `AttributeSet->OnUnitDied.RemoveAll(this);`.
     - 若 `ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit()`, 调用 `OwnerUnit->ClearActionHandler();`.
     - 调用 `ClearBattleAbilities();`.
   - 在 `InitializeBattleUnit`:
     - 移除 `InEnemyCharacterUnit` 判空与 `SetEnemyCharacterUnit` 调用.
     - 记录 `bTriggersBattleSettlementOnDeath = bInTriggersBattleSettlementOnDeath;`.
     - 绑定宿主动作委托:
       ```cpp
       OwnerUnit->SetActionHandler(FCleanSoftTissueUnitActionHandler::CreateUObject(
       	this, &UCleanSoftTissueBattleComponent::TryActivateBattleAbilityByTag));
       ```
     - 若后续 `InitAttributes` / `LearnBattleAbilities` / `QueueInitialBattleAction` 任一步失败, 清理已绑定委托 (`OwnerUnit->ClearActionHandler();`) 再返回 `false`.
   - 在 `LearnBattleAbilities`:
     - 校验 `!AbilityClass || AbilityClass->HasAnyClassFlags(CLASS_Abstract) || !InstanceActionTag.IsValid() || BattleAbilityHandlesByTag.Contains(InstanceActionTag)`.
     - 直接走宿主 ASC 原生 API 授技:
       ```cpp
       FGameplayAbilitySpec AbilitySpec(AbilityClass, 1);
       AbilitySpec.GetDynamicSpecSourceTags().AddTag(InstanceActionTag);
       const FGameplayAbilitySpecHandle AbilityHandle = AbilitySystemComponent->GiveAbility(AbilitySpec);
       ```
     - 校验 `AbilityHandle.IsValid()` 与 `ActionAbility != nullptr` 后调用 `ActionAbility->InitializeBattleAction(...)`, 写入 `BattleAbilityHandlesByTag.Add(InstanceActionTag, AbilityHandle);`.
     - 注意校验失败时若 `AbilityHandle.IsValid()` 但 `ActionAbility == nullptr`, 先 `CancelAbilityHandle` + `ClearAbility` 再调 `ClearBattleAbilities()`, 避免泄漏无效句柄.
   - 实现 `TryActivateBattleAbilityByTag`:
     ```cpp
     //按实例行动标签O(1)查找句柄并通过宿主ASC激活战斗GA
     bool UCleanSoftTissueBattleComponent::TryActivateBattleAbilityByTag(const FGameplayTag& ActionTag)
     {
     	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
     	const FGameplayAbilitySpecHandle* AbilityHandle = BattleAbilityHandlesByTag.Find(ActionTag);
     	if (!AbilitySystemComponent || !AbilityHandle || !AbilityHandle->IsValid())
     	{
     		print_dev(Battle, Warning, TEXT("UCleanSoftTissueBattleComponent::TryActivateBattleAbilityByTag missing handle tag=%s"),
     			*ActionTag.ToString());
     		return false;
     	}
     	return AbilitySystemComponent->TryActivateAbility(*AbilityHandle, false);
     }
     ```
   - 在 `ClearBattleAbilities`:
     - 拷贝 `BattleAbilityHandlesByTag` 中全部有效句柄后立刻 `BattleAbilityHandlesByTag.Reset()`, 再逐个对 `AbilitySystemComponent` 调用 `CancelAbilityHandle(Handle)` 与 `ClearAbility(Handle)` (与原逻辑一致, 保留同一 Unit 上其他玩法可能持有的非战斗状态).
   - 在 `ShouldTriggerBattleSettlementOnDeath`:
     - 直接 `return bTriggersBattleSettlementOnDeath;`.

### Step 5: 更新 `UCleanSoftTissueBattleFlowComponent` 与 `UCleanSoftTissueBattleAttackGA`

1. `Public/Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h`:
   - 在只读查询区域新增阵营单位查询函数 (保持 `FBattleUnitGroup` 与 `FBattleActionQueueEntry` 原封不动):
     ```cpp
     UFUNCTION(BlueprintCallable, Category = "Battle") ACleanSoftTissueCharacter* GetTeamCharacter(EBattleTeam Team) const; //获取指定阵营主角单位
     UFUNCTION(BlueprintCallable, Category = "Battle") ACleanSoftTissuePet* GetTeamPet(EBattleTeam Team) const; //获取指定阵营灵宠单位
     UFUNCTION(BlueprintCallable, Category = "Battle") void GetTeamUnits(EBattleTeam Team, TArray<ACleanSoftTissueUnit*>& OutUnits, bool bAliveOnly = true) const; //获取指定阵营当前单位列表(主角与灵宠)
     ```
2. `Private/Gameplay/Battle/CleanSoftTissueBattleFlowComponent.cpp`:
   - **删除** `#include "Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.h"`.
   - 在 `ExecuteNextActionQueue` (原 231-238 行):
     ```cpp
     CapturePendingPlaybackStep(NextBattleTeam, BattleUnit, ActionTag);
     if (!BattleUnit->ExecuteActionByTag(ActionTag))
     {
     	print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::ExecuteNextActionQueue execute action failed unit=%s tag=%s"),
     		*BattleUnit->GetName(), *ActionTag.ToString());
     	ReturnBattleResult(EBattleEndReason::Error, EBattleTeam::Invalid);
     	return false;
     }
     ```
   - 实现 `GetTeamCharacter`, `GetTeamPet`, `GetTeamUnits`:
     - `GetTeamCharacter`: 从 `BattleUnits.Find(Team)` 取 `Group->Character.Get()`, `IsValid` 则返回否则 `nullptr`.
     - `GetTeamPet`: 从 `BattleUnits.Find(Team)` 取 `Group->Pet.Get()`, `IsValid` 则返回否则 `nullptr`.
     - `GetTeamUnits`: 先 `OutUnits.Reset()`, 再依次检查 `Character` 与 `Pet`; 当 `bAliveOnly == true` 时通过 `FindComponentByClass<UCleanSoftTissueBattleComponent>()` 检查 `BattleComp && BattleComp->IsAlive()` 后加入 `OutUnits`.
   - 在 `SpawnBattleUnits` (原 549-563 行):
     - 不再需要取 `OpponentBattleComponent`, 直接调用:
       ```cpp
       SelfBattleComponent->InitializeBattleUnit(BattleTeam, *TeamData, this, DefaultBattleAbilities, true)
       ```
3. `Private/Gameplay/Battle/Abilities/CleanSoftTissueBattleAttackGA.cpp`:
   - 在 `ActivateAbility` (原 29-31 行), 改向 `BattleFlowComponent` 查询敌方主角目标:
     ```cpp
     UCleanSoftTissueBattleComponent* AttackerComponent = GetBattleComponent();
     UCleanSoftTissueBattleFlowComponent* FlowComponent = BattleFlowComponent.Get();
     const EBattleTeam TargetTeam = AttackerComponent
     	? GetOppositeFaction(AttackerComponent->GetBattleFaction()) : EBattleTeam::Invalid;
     ACleanSoftTissueUnit* TargetUnit = FlowComponent ? FlowComponent->GetTeamCharacter(TargetTeam) : nullptr;
     ```
   - 同步补齐头文件: `#include "Base/Core/Unit/Character/CleanSoftTissueCharacter.h"` (供 `ACleanSoftTissueCharacter*` 隐式转 `ACleanSoftTissueUnit*`) 与 `#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleHelper.h"` (`GetOppositeFaction` 定义于该头文件第 35 行).

### Step 6: 补充/确认自动化测试 (可选增强, 均在 `YES` 权限范围内)

- 在 `Private/Z_Tests/CleanSoftTissueBattleFlowTests.cpp` 中可补充轻量断言或新增用例:
  1. 未绑定动作委托的裸 `ACleanSoftTissueUnit` 调用 `ExecuteActionByTag` 返回 `false` 且不崩溃.
  2. 战斗运行期间 (如在 `OnBattleStarted` 回调中), `GetTeamCharacter(Myself)` / `GetTeamCharacter(Enemy)` 返回有效单位且与 `GetTeamUnits` 一致.

## 4. 代码质量与规范红线 (`AGENTS.md` 必查项)

- 标点仅允许 ASCII (`,` `.` `:` `;` `?` `!` `(` `)`), 严禁全角标点.
- 注释仅用 `//`, 严禁 `/* */` 与 `/** */`, `//` 后**不接空格** (例: `//获取指定阵营主角单位`).
- 所有 `#include` 必须相对 `Public/` 根写完整路径.
- 所有新增函数必须写职责注释; 命名使用完整英文单词, 禁用无约定缩写.
- 日志仅用 `print` / `print_dev`, 正文只允许 ASCII 英文且以 `类名::函数名` 开头, 禁止直接 `UE_LOG`.
- 热路径保持 `O(1)` 哈希表查找, 禁止在 `ExecuteActionByTag` / `TryActivateBattleAbilityByTag` 引入线性扫描.

## 5. 验收标准与收工必做步骤

1. **全库引用残留扫描**:
   - 确认全库不再残留 `GiveAbilityWithTag`, `TryActivateAbilityByTag`, `FindAbilityHandleByTag`, `RemoveAbilityByTag`, `ClearAbilities`, `SetCompanionPet`, `GetCompanionPet`, `SetOwnerCharacter`, `GetOwnerCharacter`, `SetEnemyCharacterUnit`, `GetEnemyCharacterUnit`.
   - 确认 `CleanSoftTissueBattleFlowComponent.h/.cpp` 不再包含 `CleanSoftTissueAbilitySystemComponent.h`.
   - 确认 `Public/Base/` 与 `Private/Base/` 下零文件 `#include` `Gameplay/`.
2. **编译验证 (仅允许 `DebugGame Editor + Win64`)**:
   - 使用 `%UE_ENGINE_DIR%\Engine\Build\BatchFiles\Build.bat CleanSoftTissueEditor Win64 DebugGame -Project="Game/CleanSoftTissue/CleanSoftTissue.uproject" -WaitMutex -FromMsBuild -MaxParallelActions=6` 编译通过, 0 errors.
3. **运行时测试验证**:
   - 运行 `Automation RunTests CleanSoftTissue.Battle; Quit`, 全部战斗测试 (`>= 8` 项) 退出码 `0` 且 `Result={Success}`.
   - 运行 `-run=CleanSoftTissueAssetSetup`, 退出码 `0`, `failCount=0`, `default scenario spine smoke ok=1`.
4. **刷新架构看板并核对解耦指标**:
   - 在 `Game/CleanSoftTissue` 下运行 `python Docs/Architecture/architecture_board.py` (或 `py -3 Docs/Architecture/architecture_board.py`).
   - 核对刷新结果:
     - 越层依赖检查 (`Base/Support -> Gameplay/Editor/Lua`) = `0`.
     - `mutualPairs` 中 `ACleanSoftTissueCharacter <-> ACleanSoftTissuePet` 已消失 (`mutual` 从 `7` 降至 `6`).
     - `cls_UCleanSoftTissueBattleFlowComponent` 到 `cls_UCleanSoftTissueAbilitySystemComponent` 无依赖边.
5. **收工汇报与权限回收询问**:
   - 在仓库根运行 `git status --short`, 列出全仓库根 `CleanSoftTissue\` 下全部产物与变动, 输出每个改动文件到 `prototype_permissions.yaml` 节点权限的合规清单.
   - **必须询问用户**: 是否将 `prototype_permissions.yaml` 中的 `cls_UCleanSoftTissueBattleFlowComponent` 从本次临时 `YES` 恢复为 `NO` (并在恢复后重新刷新 `ArchitectureBoard.html`).
