# Unit 技能容器与灵宠归属的架构取舍结论

> 记录时间: 2026-11-26. 依据: 当前源码与 `Docs/Architecture/prototype_permissions.yaml` 权限现状.
> 整理说明: 原文中的本机绝对路径链接已按 AGENTS.md 多机同步规则改为仓库相对路径 (下文路径均相对仓库根); 标点按书写规范统一为 ASCII.

## 问题 1: Base 的 `ACleanSoftTissueUnit` 是否只用数组存已学 GA 的 `FGameplayTag`, 不在 `UCleanSoftTissueAbilitySystemComponent` 激活技能?

**结论: 不建议在 `ACleanSoftTissueUnit` 里单独加一个 `TArray<FGameplayTag>`, 也暂时不建议去掉 `UCleanSoftTissueAbilitySystemComponent::TryActivateAbilityByTag`.**

拆成两层看更清楚:

### 1. 为什么不建议在 Base Unit 上用 `TArray<FGameplayTag>` 存"当前学到的 GA"

- **真源错位**: `ACleanSoftTissueUnit` 是随玩法进出临时 `Spawn` / `Destroy` 的场景 Actor (`Game/CleanSoftTissue/Source/CleanSoftTissue/Private/Gameplay/Default/CleanSoftTissueScenarioDefault.cpp:88-96`, `Game/CleanSoftTissue/Source/CleanSoftTissue/Private/Gameplay/Battle/CleanSoftTissueBattleFlowComponent.cpp:243-256`). 玩家"学到了哪些技能"的持久真源在存档 / Lua / 阵容数据 (`data.lua` / `FBattleTeamData`), 不在临时 Unit 上.
- **重复数据且复杂度退化**: 战斗中已授予的技能标签已经分别存在 `Game/CleanSoftTissue/Source/CleanSoftTissue/Public/Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h:106` 的 `GrantedBattleAbilityTags` (`TSet`) 和 `Game/CleanSoftTissue/Source/CleanSoftTissue/Public/Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.h:30` 的 `AbilityHandlesByTag` (`TMap<FGameplayTag, FGameplayAbilitySpecHandle>`) 里. 再在 Unit 上挂一个 `TArray<FGameplayTag>` 会制造多份真源, 且查找 / 去重退化为 `O(n)`.
- **GAS 激活绕不开 ASC**: UE GAS 必须先经 `UAbilitySystemComponent::GiveAbility` 拿到 `FGameplayAbilitySpecHandle`, 激活也必须经 `ASC->TryActivateAbility(...)`, 仅靠 `FGameplayTag` 数组无法直接驱动 GA.

### 2. `TryActivateAbilityByTag` 留在 `UCleanSoftTissueAbilitySystemComponent` 还是移到战斗侧?

- **当前机制并不会在非战斗激活技能**: `Game/CleanSoftTissue/Source/CleanSoftTissue/Public/Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.h:17-23` 只是对引擎 `UAbilitySystemComponent` 的薄包装 (把原本 `O(n)` 的标签查找做成 `O(1)` 哈希表索引), 属于被动的工具能力; 非战斗玩法不授予 GA, 不调用它, 不会触发任何激活.
- **实际调用耦合与权限约束**: 目前全库唯一调用 `TryActivateAbilityByTag` 的地方是 `Game/CleanSoftTissue/Source/CleanSoftTissue/Private/Gameplay/Battle/CleanSoftTissueBattleFlowComponent.cpp:231-232`:

```cpp
UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = BattleUnit->GetUnitAbilitySystemComponent();
if (!AbilitySystemComponent || !AbilitySystemComponent->TryActivateAbilityByTag(ActionTag))
```

  这样设计的好处是流程组件不依赖 `UCleanSoftTissueBattleComponent`, 也无需在每次行动时 `FindComponentByClass`. 且 `UCleanSoftTissueBattleFlowComponent` 在 `Game/CleanSoftTissue/Docs/Architecture/prototype_permissions.yaml:76` 中权限为 `NO`, 如果移走 `TryActivateAbilityByTag`, 必须同步改动流程组件 (需先切换权限).

### 建议做法

- 保留 `UCleanSoftTissueAbilitySystemComponent` 作为 Base 层通用的薄 GAS 容器 (非战斗不授技即空载);
- 如果希望外部或 UI 方便地查询"当前 Unit 上已经挂了哪些 GA 的 Tag", 直接在 `UCleanSoftTissueAbilitySystemComponent` 增加只读查询接口 (如 `HasAbilityTag` / `GetGrantedAbilityTags`, 直接读 `AbilityHandlesByTag` 的键集合), 不另建数组;
- 如果未来决心让 Base Unit 彻底成为"无 GAS 的纯视觉壳", 那就应该连 `AbilitySystemComponent` 一起退回战斗组件按需动态挂载, 而不是改在 Unit 上留一个 Tag 数组 (不过这需要同步调整已锁 `NO` 的 `BattleFlowComponent`).

## 问题 2: 把"随行灵宠 / 所属主人"从 Base 移到战斗侧, `UCleanSoftTissueBattleComponent` 需要拆开吗?

### 第一部分: 移出 Base 层 - 强烈赞同

- 当前 `Game/CleanSoftTissue/Source/CleanSoftTissue/Public/Base/Core/Unit/Character/CleanSoftTissueCharacter.h:19-27` 的 `CompanionPet` 和 `Game/CleanSoftTissue/Source/CleanSoftTissue/Public/Base/Core/Unit/Pet/CleanSoftTissuePet.h:19-27` 的 `OwnerCharacter` 全库目前零调用, 反而让 Base 下的 `Character/` 与 `Pet/` 产生了双向 `#include` 互相依赖.
- `Game/CleanSoftTissue/Source/CleanSoftTissue/Private/Base/Core/Unit/Pet/CleanSoftTissuePet.cpp:12-27` 里 `SetOwnerCharacter` 附带的"同步默认朝向"逻辑, 本质上只是一句 `Pet->GetVisualComponent()->SetDefaultFacing(...)`, 由生成方 (战斗或主城展示玩法) 直接设置即可, 不需要通过绑定主人指针来间接完成.
- 非战斗展示场景 (例如主城舞台同时展示主角和灵宠, 或图鉴单独展示无主灵宠) 由对应 Scenario 自己持有两个展示 Unit 指针即可, Base 的 `Unit / Character / Pet` 回归纯粹的展示, 播动画, 朝向与查询职责.

### 第二部分: `UCleanSoftTissueBattleComponent` 是否需要拆开?

先看战斗中角色 (Character) 与灵宠 (Pet) 的差异:

- **共性 (约 80%)**: 阵营, 战斗属性集, 接入行动队列, 授予 / 清理 `UCleanSoftTissueBattleGA`, 伤害结算, 播 Spine 动作.
- **明确差异 (约 20%)**:
  1. **胜负结算权**: 角色死亡判输赢, 灵宠死亡不判输赢 (当前 `Game/CleanSoftTissue/Source/CleanSoftTissue/Private/Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.cpp:318-322` 已经被迫用 `OwnerUnit->IsA<ACleanSoftTissueCharacter>()` 硬编码区分了).
  2. **关系方向相反**: 角色持有"随行灵宠", 灵宠持有"所属主人" (且未来可能是 1 主角带多灵宠, 不会对称).
  3. **后续玩法分化**: 灵宠往往有专属机制 (例如属性按比例继承主人, 不可被选中 / 无血条, 主人攻击后协战, 给主人挂光环 / 护盾, 行动标签走 `Myself.Pet.*` 而非 `Myself.Character.*`).

给出三种可行设计及适用边界:

| 方案 | 结构 | 优点 | 缺点 / 适用前提 |
| --- | --- | --- | --- |
| **方案 A: 基类 + 两个轻量派生组件 (推荐)** | `UCleanSoftTissueBattleComponent` (Abstract 基类) 派生 `UCleanSoftTissueCharacterBattleComponent` 与 `UCleanSoftTissuePetBattleComponent` | 1. 80% 公共逻辑留在基类, `BattleGA` 与 `BattleFlowComponent` 继续只认基类指针, **无需改动权限为 `NO` 的 `BattleFlowComponent`**.<br>2. 角色只存 `CompanionPetBattleComponent`, 灵宠只存 `OwnerCharacterBattleComponent`, 字段互不污染.<br>3. `ShouldTriggerBattleSettlementOnDeath()` 等变成虚函数多态, 干掉 `IsA<ACleanSoftTissueCharacter>()`.<br>4. 后续加协战 / 继承属性 / 不可被选中极好扩展. | 需按规则先在 `Game/CleanSoftTissue/Docs/Architecture/prototype_permissions.yaml` 登记 2 个新组件节点再建文件. |
| **方案 B: 不拆类, 单组件 + 角色枚举** | 仍在 `UCleanSoftTissueBattleComponent` 内加 `EBattleUnitRole` (`Character` / `Pet`) 与关系引用 | 零新增类 / 文件, 改动最小. | 角色与灵宠的专属字段和 `if (Role == Pet)` 分支会越堆越多; 仅适合"灵宠几乎完全等同于不能判负的普通角色"的极简设计. |
| **方案 C: 组件不存关系, 由 `BattleFlowComponent` 集中查** | 复用 `Game/CleanSoftTissue/Source/CleanSoftTissue/Public/Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h:15-21` 已有的 `BattleUnits[Faction]` (`{Character, Pet}`), 增加按阵营查主角 / 灵宠的接口 | 彻底消除双向弱引用维护, 不存在同步遗漏. | 1. 需先解锁 `BattleFlowComponent` 的 `NO` 权限.<br>2. 强绑定"每阵营 1 主角 + 1 灵宠", 未来若扩展多角色或多灵宠还要拆回来. |

**综合推荐**:

- **选方案 A (抽象基类 + `CharacterBattleComponent` / `PetBattleComponent`)**: 既把关系和差异干净地收口到 `Gameplay/Battle`, 又能兼容现有的 `UCleanSoftTissueBattleGA` 和已锁 `NO` 的 `BattleFlowComponent` (`FindComponentByClass<UCleanSoftTissueBattleComponent>()` 天然多态命中子类).
- 如果灵宠设计规划里**每方固定 1 主角 + 1 灵宠且短期内灵宠只做普攻**, 也可以先走**方案 B** 过渡, 等灵宠专属机制 (继承属性 / 不可被选中 / 协战光环) 真正落地时再拆成方案 A.

## 下一步确认

如果按这套思路落地重构, 需要先确认两点:

1. **问题 1**: 保持 `UCleanSoftTissueAbilitySystemComponent` 现状 (仅按需补只读 Tag 查询接口), 还是希望把 `TryActivateAbilityByTag` 迁出 Base 层 (若迁出需同步确认解锁 `UCleanSoftTissueBattleFlowComponent`)?
2. **问题 2**: 清理 `ACleanSoftTissueCharacter` / `ACleanSoftTissuePet` 中的双向引用后, 战斗侧选 **方案 A (拆为基类 + Character / Pet 两个派生组件, 需在 `prototype_permissions.yaml` 登记新节点)**, 还是 **方案 B (暂留单组件)**?
