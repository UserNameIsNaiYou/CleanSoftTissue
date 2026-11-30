# Plan: M1 ~ M2 战斗可玩闭环与机制全亮方案

> 记录时间: 2026-11-30. 读者: 人 + AI. 状态: 生效.
> 规范依据: `AGENTS.md`, `Docs/Architecture/prototype_permissions.yaml`, `Docs/Decisions/ADR_0006_战斗UI三轨GAS解耦与表现回传.md`, `Docs/GLOSSARY.md`.

## 1. 目标与减法清单

本方案聚焦"个人练手 + 面试作品"的前两个里程碑 (**M1 + M2**): 先把当前断掉的战斗端到端链路接通, 再通过 GAS 标准三轨把表现与机制全部点亮, 跑通 1 个真实 Lua 定制大招, 让 UE 编辑器里点 Play 就能完整打完一场肉眼可见的 1v1 / 2v1 战斗.

### 1.1 明确不做 (减法清单)

- **不做** HUD 倍速 (`1x/2x/4x`) 与暂停逻辑: M1~M2 直接隐藏 `Btn_Sp2` 和 `Btn_Pause`, 避免分散精力.
- **不做** `FBattleFeedbackEvent` 妥协结构体: UI 同步一律走 GAS 三轨 (`ADR_0006`).
- **不做** 自动化测试: 遵守 `AGENTS.md`, 只保证 `DebugGame Editor + Win64` 编译通过与同步改好 Lua 调用点, 运行效果进编辑器实测.
- **不做** 2v2 敌方灵宠 HUD, 装备/背包, 离线挂机, 存档 (留给 M3) 与架构看板脚本改造.
- **不做** 海量怪物/技能填表: 只调好 3 档代表怪 + 1 只主角灵宠 + 1 个真实 Lua 大招.

---

## 2. 核心架构与数据流

### 2.1 开战与舞台接线 (M1)

```mermaid
flowchart LR
    PREP["PageBattlePrep / data.lua"] -->|"BuildStartBattleData (新版Units Map)"| HUD["WBP_BattleHUD.lua"]
    HUD -->|"SetStartBattleData + BeginBattle"| SCEN["ACleanSoftTissueScenarioBattle"]
    SCEN -->|"TryStartBattle"| FLOW["UCleanSoftTissueBattleFlowComponent"]
    FLOW -->|"Spawn + 站位 + ApplySpineByTag"| UNIT["ACleanSoftTissueUnit (Character/Pet)"]
    FLOW -->|"OnBattleStarted"| HUD
```

### 2.2 GAS 三轨实时反馈 (M2)

```mermaid
flowchart TD
    SUB["BattleSkillSubsystem / BattleGA"] -->|"DamageGE / HealShieldGE / Energy"| ASC["UCleanSoftTissueAbilitySystemComponent"]
    SUB -->|"BuffStatGE (Battle.State.*)"| ASC
    SUB -->|"ExecuteGameplayCue (GameplayCue.Battle.*)"| ASC
    ASC -->|"1. OnAttributeValueChanged (HP/Shield/Energy)"| HUD["WBP_BattleHUD.lua"]
    ASC -->|"2. OnGameplayTagChanged (Stunned等)"| HUD
    ASC -->|"3. OnGameplayCueExecuted (飘字/暴击/闪避/战报)"| HUD
```

---

## 3. 详细设计与改动清单

### 3.1 M1: 接通端到端舞台与修复流程缺陷 (先打完一局)

1. **`ACleanSoftTissueScenarioBattle` (需解锁 `NO -> YES`)**:
   - 补齐 `FStartBattleData PendingStartBattleData` 缓存成员与蓝图/Lua 可调接口:
     - `SetStartBattleData(const FStartBattleData& InStartBattleData)`
     - `GetStartBattleData() const`
     - `GetBattleFlowComponent() const`
   - `AcquireStartData(FStartBattleData& OutData)` 直接输出 `PendingStartBattleData`.
   - `OnExit` 离开战斗场景时清理舞台残留单位 (调用 `FlowComponent->ClearBattleStage()`).

2. **`FBattleUnitData` (`CleanSoftTissueBattleTypes.h`, 当前 `YES`)**:
   - 新增两个视觉配置字段, 供生成单位时自动套骨骼与缩放:
     - `FGameplayTag SpineTag` (骨骼标签, 传给 `ApplySpineByTag`)
     - `float VisualScale = 1.0f` (舞台缩放)

3. **`UCleanSoftTissueBattleFlowComponent` (当前 `YES`, 其中 `FBattleActionQueueEntry` 需解锁 `NO -> YES`)**:
   - **默认单位类兜底**: `ResolveBattleUnitClass` 当蓝图未配置 `BattleUnitClasses` 时, 按 `UnitTag` 回退到默认类 (`FriendlyCharacter` / `EnemyCharacter` / `Pet`), 防止空表导致开战直接失败.
   - **舞台站位与骨骼绑定**: `SpawnBattleUnits` 根据 `UnitTag` 取 `CleanSoftTissueBattleRule` 里的 4 个默认站位 (`MyselfCharacterSlotLocation` 等) 作为 `SpawnActor` 坐标, 生成后立即调用 `ApplySpineByTag(UnitData.SpineTag)` 与 `SetActorScale3D(FVector(VisualScale))`, 并按阵营设置朝向后播 `Idle` 循环动画.
   - **终局定格不毁单位**: `ReturnBattleResult` 只置 `bBattleStart = false`, 清空 `ActionQueue` 与当前活跃行动, **不再调用 `ClearPreviousBattle()`**, 保留双方单位在舞台上定格展示; 改为在下次 `TryStartBattle` 开头与 `EndPlay` / 新增 `ClearBattleStage()` 中统一销毁旧单位.
   - **修复跨回合插队下标错位 Bug**: `ExecuteNextActionQueue` 在 `while` 推进回合广播 `OnBattleRoundChanged` 之后, 若期间有灵宠或 Buff 向 `ActionQueue` 插入了 `RemainingTime == 0` 的立即行动, 需先对旧条目扣除 `ActionTime`, 再重新调用 `FindNextAction(NextActionIndex)` 选出真正最高优先级行动 (避免新插队行动被漏选或误扣时间).

4. **`UCleanSoftTissueBattleDeathGA` (当前 `YES`)**:
   - 改为走基类 `BeginActionAnimation(ECleanSoftTissueUnitAnimSlot::Death)` 等待死亡动画播完 (无骨骼时自动保底同步回调).
   - 在 `OnActionAnimationComplete()` 中结束自身 GA 并调用 `StopBattleFromAbility(TEXT("UnitDied"), EndReason, Winner)`, 保证肉眼完整看到死亡倒下动作并定格末帧后才弹出结算窗.

5. **Lua 开战输入与 HUD 基础接线 (`data.lua`, `WBP_BattleHUD.lua`, 当前 `YES`)**:
   - `data.lua::BuildStartBattleData(setup)` 改为构造新版 `FStartBattleData -> TeamDatas[Team].Units[UnitTag] = FBattleUnitData`:
     - 主角与敌方主角装入 `UnitName`, `SpineTag`, `VisualScale`, `Attributes`, 以及完整 `BattleSkillTags` (`Normal`, `Counter`, `Death`, 可选 `Active`, 可选 `Passive`).
     - 若配置了我方/敌方灵宠, 把灵宠加成并入主人属性, 并写入 `Battle.Unit.Myself.Pet` / `Battle.Unit.Enemy.Pet` 单位 (只带 `PetActive` 标签, 不带 `Counter`/`Death`).
   - `WBP_BattleHUD.lua`:
     - `RefreshInitialHeader` 改读新版 `startData.TeamDatas:Find(Team).Units:Find(UnitTag)`.
     - M1~M2 隐藏 `Btn_Sp2` 和 `Btn_Pause` (不显示未实装的倍速/暂停按钮).
     - `BindBattleEvents` 先接通 `OnBattleStarted / OnBattleRoundChanged / OnBattleActionStarted / OnBattleResultReturned`, 确保点开战能跑完一整局并弹出结算窗.

---

### 3.2 M2: GAS 三轨 UI 反馈 + 1 个真实 Lua 大招 + 3 档演示怪

1. **GAS 三轨通用转发 (`UCleanSoftTissueAbilitySystemComponent`, 当前 `YES`)**:
   - 在 `Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.h/.cpp` 新增 3 个跨玩法通用动态委托 (零 `Gameplay` 依赖):
     - `OnAttributeValueChanged(FName AttributeName, float NewValue, float OldValue)` + `WatchAttribute(const FGameplayAttribute& Attribute)`
     - `OnGameplayTagChanged(FGameplayTag Tag, int32 NewCount)` + `WatchGameplayTag(const FGameplayTag& Tag)`
     - `OnGameplayCueExecuted(FGameplayTag CueTag, const FGameplayCueParameters& Parameters)`
   - 新增 `ExecuteLocalGameplayCue(const FGameplayTag& CueTag, const FGameplayCueParameters& Parameters)`: 内部调用标准 `ExecuteGameplayCue(CueTag, Parameters)` 并同步触发 `OnGameplayCueExecuted` 委托 (确保纯 C++/Lua 环境下不依赖额外蓝图资产扫描也能稳定触达 HUD, 同时保留标准 GameplayCue 扩展口).
   - `UCleanSoftTissueBattleComponent::InitializeUnitAndBattleAttributes` 初始化完属性集后, 替宿主 `ASC` 注册监听 `HP`, `Shield`, `Energy`, `MaxEnergy` 四个动态属性与 `Battle.State.Stunned` 状态标签.

2. **新增 Cue 与标记标签 (`DefaultGameplayTags.ini` + `CleanSoftTissueBattleGameplayTags`)**:
   - Cue 标签: `GameplayCue.Battle.Damage`, `GameplayCue.Battle.Dodge`, `GameplayCue.Battle.Heal`, `GameplayCue.Battle.Shield`, `GameplayCue.Battle.Stun`.
   - 瞬态标记标签 (放入 `FGameplayCueParameters::AggregatedSourceTags`): `Battle.CueFlag.Crit`, `Battle.CueFlag.Combo`, `Battle.CueFlag.Counter`, `Battle.CueFlag.Pet`, `Battle.CueFlag.Dot`, `Battle.CueFlag.StunSkipped`.

3. **结算侧触发标准 Cue (`CleanSoftTissueBattleSkillSubsystem`, `BattleAttackGA`, `BattleGA`)**:
   - `ResolveHitByTag`: 闪避发 `GameplayCue.Battle.Dodge`; 命中发 `GameplayCue.Battle.Damage` (`RawMagnitude = Damage`, `NormalizedMagnitude = ShieldAbsorbed`, 按需写入 `Crit/Combo/Counter/Pet` Flag); 吸血发 `GameplayCue.Battle.Heal`; 击晕发 `GameplayCue.Battle.Stun`.
   - `ApplyResourceChange` / `ApplyDotInstance`: 治疗发 `Heal`, 护盾发 `Shield`, DoT 扣血发 `Damage` (带 `Battle.CueFlag.Dot`).
   - `BattleGA::TrySkipByStun`: 被控跳过时发 `GameplayCue.Battle.Stun` (带 `Battle.CueFlag.StunSkipped`).

4. **`WBP_BattleHUD.lua` 接通 GAS 三轨**:
   - `OnBattleStarted` 回调中通过 `flow:FindBattleUnit(MyselfCharacterTag)` 和 `FindBattleUnit(EnemyCharacterTag)` 拿到双方主角的 `ASC`, 绑定:
     - `OnAttributeValueChanged`: 收到 `HP` 刷双层残影血条, 收到 `Shield` / `Energy` 刷新护盾/能量展示.
     - `OnGameplayTagChanged`: 收到 `Battle.State.Stunned` 显示/清除被控状态.
     - `OnGameplayCueExecuted`: 按 `CueTag` 播伤害/暴击/连击/闪避/回血/护盾/击晕飘字并追加战报日志.
   - 重开或退出界面时清理旧 `ASC` 绑定, 防止重复回调.

5. **1 个真实 Lua 定制大招 (`Lua/gameplay/battle/skills/hero_zhanxian_ult.lua`)**:
   - 在 `DT_Skill_Import.csv` 中新增/配置主角大招 `Battle.Skill.Active.ZhanXian` (`DisplayName = 斩仙剑诀`, `Category = ActiveUlt`, `EnergyCost = 10000`, `LuaModulePath = gameplay.battle.skills.hero_zhanxian_ult`, `AnimationSlot = Skill`, 配施法/受击特效 ID).
   - 脚本仅覆写 `OnHitFrame(self, ga)` 钩子 (其余生命周期 `OnGranted / OnActivate / OnAnimComplete / OnEnd` 自动走 C++ 默认逻辑, 完整演示局部钩子覆写能力):
     - 读取主角当前 `HP / MaxHP`, 按已损失血量比例动态提高伤害倍率 (`基础 150% + 已损血比例 * 100%`, 最高 `250%`), 调用 `SkillSubsystem` 落地一次可暴击伤害;
     - 同时给敌方施加 2 回合灼烧 DoT (`RoundStart` 每回合按主角攻击 30% 扣血).
   - 同步把 `DT_Skill_Import.csv` 重新导入 `DT_Skill.uasset` (确保游戏内能读到新行).

6. **3 档梯度演示怪 (`DT_Monster_Import.csv` + `data.lua` 主角默认面板)**:
   - 调整 `DT_Monster_Import.csv` 中前 3 个代表怪 (其余保持兼容), 配合主角默认面板让每局稳定打 4~6 回合:
     - **第 1 关 小怪 (`100001 黑翅狂鸟`)**: 常规数值, 无大招无灵宠, 2~3 回合打完, 验证基础普攻, 暴击, 血条与死亡定格.
     - **第 2 关 精英 (`100009 黑翅狂鸟精英`)**: 提高 `Counter=3500`, `Combo=3000`, `Dodge=2000`, 携带伴生灵宠 `112005`, 稳定展示连击, 反击插队, 闪避与灵宠出手.
     - **第 3 关 Boss (`101001 镇双山`)**: 较高血量 + 开场增益被动 `10003` + 大招 `Battle.Skill.Active.Default` + 伴生灵宠 `113001`, 稳定打满 5~7 回合, 完整展示双方满能大招 (含主角 Lua 斩仙剑诀 + 灼烧 DoT), 灵宠, Buff 与残血反杀.
   - 同步重新导入 `DT_Monster.uasset`, 并给 `data.lua` 主角默认配上 `Battle.Skill.Active.ZhanXian` 与默认灵宠 (如 `111001 灵狐` 或 `111003 山猿`).

---

## 4. 精确权限门清单

开工前需先由用户确认放开以下 **2 个 `NO` 节点** 并登记 **1 个新增 Lua 脚本节点**:

| 节点键 (`prototype_permissions.yaml`) | 对应文件 | 当前权限 | 需要权限 | 用途 |
| :--- | :--- | :---: | :---: | :--- |
| `cls_ACleanSoftTissueScenarioBattle` | `Public/Gameplay/Battle/CleanSoftTissueScenarioBattle.h`<br>`Private/Gameplay/Battle/CleanSoftTissueScenarioBattle.cpp` | `NO` | **`YES`** | 补齐 `SetStartBattleData` / `GetStartBattleData` / `GetBattleFlowComponent` 与离场清理 |
| `cls_FBattleActionQueueEntry` | `Public/Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h` | `NO` | **`YES`** | 与同文件 `BattleFlowComponent` 一致, 解除同文件修改冲突 |
| `lua_Lua_gameplay_battle_skills_hero_zhanxian_ult_lua` | `Lua/gameplay/battle/skills/hero_zhanxian_ult.lua` | 未登记 | **新增 `YES`** | M2 主角 Lua 定制大招脚本 |

以下涉及修改的文件**当前全部已是 `YES`**, 无需改权限:
- `Public/Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.h` / `.cpp` (`cls_UCleanSoftTissueAbilitySystemComponent`: `YES`)
- `Public/Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h` (`cls_FBattleUnitData`: `YES`)
- `Public/Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h` / `.cpp` (`cls_UCleanSoftTissueBattleFlowComponent`: `YES`)
- `Public/Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h` / `.cpp` (`cls_UCleanSoftTissueBattleComponent`: `YES`)
- `Public/Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h` / `.cpp` (`ns_CleanSoftTissueBattleGameplayTags`: `YES`)
- `Public/Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h` / `.cpp` (`cls_UCleanSoftTissueBattleGA`: `YES`)
- `Public/Gameplay/Battle/Abilities/CleanSoftTissueBattleAttackGA.cpp`, `CleanSoftTissueBattleDeathGA.cpp` (`YES`)
- `Public/Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillSubsystem.h` / `.cpp` (`cls_UCleanSoftTissueBattleSkillSubsystem`: `YES`)
- `Lua/common/data.lua`, `Lua/UserWidget/Battle/WBP_BattleHUD.lua` (`YES`)
- 配置与表文件: `Game/Config/DefaultGameplayTags.ini`, `Game/Config/Csv/DT_Skill_Import.csv`, `Game/Config/Csv/DT_Monster_Import.csv` (不在源码权限表内)

---

## 5. 分期实施与验收标准

### M1: 先打完一局 (预计 1 轮改动)

- **实施顺序**:
  1. 完成上述 2 个 `NO` 节点权限切换并重读 `prototype_permissions.yaml` 确认.
  2. 改 C++: `BattleTypes.h` -> `ScenarioBattle.h/.cpp` -> `BattleFlowComponent.h/.cpp` -> `BattleDeathGA.cpp`.
  3. 改 Lua: `data.lua` -> `WBP_BattleHUD.lua` (先接开战, 隐藏倍速/暂停按钮).
  4. 执行 `Tools\build.bat` 编译 `CleanSoftTissueEditor Win64 DebugGame` 通过.
- **编辑器验收标准 (用户实测)**:
  - 从布阵页进入战斗, 主角 (+灵宠) 与怪物分别站在舞台左右两侧, 显示对应 Spine 骨骼并播放待机动作.
  - 双方按速度队列交替出手, 回合数与行动提示正常推进.
  - 任意一方血量归零时, 完整播完死亡动画并定格在末帧, 随后弹出胜负结算弹窗; 点"再战"可正常清理旧单位并开始新局.

### M2: GAS 三轨反馈 + Lua 大招 + 3 档演示怪 (预计 1 轮改动)

- **实施顺序**:
  1. 登记新增 Lua 节点权限.
  2. 改 C++: `DefaultGameplayTags.ini` + `BattleGameplayTags` -> `AbilitySystemComponent` 三轨转发 -> `BattleComponent` 注册监听 -> `BattleSkillSubsystem` / `BattleGA` / `BattleAttackGA` 触发标准 `GameplayCue`.
  3. 写 Lua: `hero_zhanxian_ult.lua` + `WBP_BattleHUD.lua` 绑定三轨委托刷新血条/护盾/能量/状态/飘字/战报.
  4. 更新 `DT_Skill_Import.csv` 与 `DT_Monster_Import.csv` 并同步导入 UE DataTable 资产.
  5. 执行 `Tools\build.bat` 编译通过, 收工刷新 `ArchitectureBoard.html` 并核对 `git status`.
- **编辑器验收标准 (用户实测)**:
  - 普攻, 暴击, 连击, 闪避, 反击, 击晕均能看到对应飘字与战报日志, 血条与残影实时下降, 能量条随普攻/受击实时上涨.
  - 主角能量满时自主插队释放"斩仙剑诀" (Lua 钩子生效), 血量越低伤害越高, 并挂上 2 回合灼烧 DoT (回合开始自动扣血与飘字).
  - 分别选 3 个演示怪 (小怪 / 精英 / Boss) 各打一局, 均可顺畅打完且无报错日志.
