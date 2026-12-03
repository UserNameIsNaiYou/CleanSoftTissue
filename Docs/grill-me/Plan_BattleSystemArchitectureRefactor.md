# 战斗系统架构降熵与单机实时演算重构方案

> 记录时间: 2026-11-28. 读者: 人 + AI (含执行侧 CodeBuddy). 状态: 待执行.
> 规范依据: `AGENTS.md`, `Docs/Architecture/prototype_permissions.yaml`, `Docs/Decisions/ADR_0004_战斗实时演算与原子效果降熵架构.md`, `Docs/GLOSSARY.md`.
> 外部资产输入: 解包资源包 `xddq_monsters_effects_pack` (执行脚本一律通过 `--pack-dir <path>` 传参, 严禁硬编码盘符路径).

## 0. 2026-12-03 资源核对更新 (XDDQ 重新归档后, 范围以本章为准)

XDDQ 目录已重新整理归档, 本章生成时的数量与路径部分过时. 已逐项核对工程入库资产与 XDDQ 归档, 本章结论覆盖正文与贴文 plan 中冲突的旧数字.

### 0.1 XDDQ 目录新结构 (数据源规范)

- 配置表: `XDDQ/configs/_tables_all/` 共 180 张规范化 JSON (`{table, columns, rowCount, rows}`, 占位行已剥离, rows 直接是数据行). `LanguageWordDB.json` 在同目录, 仍为 `[key, 文本]` 二维数组, 逐码点 XOR `0x1040` 解码. 正文 6.3 第 1 步与贴文 plan 第 4 章的解析逻辑按此更新.
- 现成索引: `XDDQ/` 根下 8 个 `INDEX_*.csv`, `name` 列已解码, icon/spine 命中已标 `Y/N`, 导表脚本可直接读取, 无需自行解密与命中试错. `INDEX_pet.csv` 与 `INDEX_spirit.csv` 各含 1 行 ID 脏数据, 解析时按 `id` 为纯数字过滤 (有效行分别为 84 与 79).
- 美术: `XDDQ/art/01_player/` 至 `art/08_item_icon/` 按类别归档, ID 到资源的映射规则与已知缺口见 `XDDQ/README.md`. 分包清单 `XDDQ/manifests/` 共 239 个.

### 0.2 工程入库资产核对结果

| 资产 | 原方案数字 | 实际核对 | 结论 |
| --- | --- | --- | --- |
| 灵宠 icon | 58 | 58 (`Game/Content/Art/icons/pets/`) | 一致 |
| 秘术 icon | 51 | 51 (`Game/Content/Art/icons/occultisms/`) | 一致 |
| 怪物 Spine | 15 个 | 14 套骨骼 (`Game/Content/Art/spines/monsters/`), 样板 15 行中 `100009 黑翅狂鸟精英` 复用 `1000090` 一套 | 行数 15 仍成立, 表述应为 15 行配 14 套 |
| 灵宠 Spine | 10 只 | 10 套, 源文件为老包 `remotePetsFight_*.skel`; 新归档 `art/02_pet/spine/` 只有 atlas + png 无骨骼数据 | 一致 |
| 特效 Spine | 10 | 10 (`Game/Content/Art/spines/effects/`) | 一致 |
| 主角 Spine | 1 (Friendly) | 1 (`Game/Content/Art/spines/players/`) | 一致 |

### 0.3 范围修订 (用户已拍板)

1. `DT_Pet` 从 58 行收敛为 12 行, 口径为配置项全部齐全 (工程 icon + 可播完整骨骼 + `PetsDB` 名称品质数值): 10 只已入库骨骼的灵宠 (`111001 灵狐`, `111003 山猿`, `112002 封豨`, `112005 蜂翁`, `113001 白泽`, `113006 狌狌`, `114001 应龙`, `114004 九尾狐`, `115001 青龙`, `115003 朱雀`), 加 2 只可从 `XDDQ/art/02_pet/spine_cdn/{appearanceId}/skeleton.skel` 补齐骨骼的灵宠 (`115009 玄青螳`, `115010 苍蝮龙`, 工程 icon 已入库). `DT_Trick` 灵宠招式同步收敛为 12 条, 总招式 3 基础 + 12 主角大招 + 12 宠技 = 27 条. 其余 46 只有 icon 无骨骼的灵宠与 26 只 `115030~115055` 无 icon 的仙品灵宠本轮不配, 待骨骼或 icon 资源补齐后再扩.
2. `DT_Character` 怪物部分维持工程现成 14 套骨骼, 15 行名单不变 (7.2 章名单有效), 不从 XDDQ 侧扩容 (可扩上限见 0.5: 65 套可播怪物骨骼, 覆盖 58 行, Boss 47).
3. `DT_Occultism` 维持 51 个: XDDQ `SpiritsDB` 79 有效行, 多出的 28 个 (`125013~126002`) 无 icon 无 Spine, 配了也无法展示.
4. `DT_BattleEffect` 维持 10 行: XDDQ `BattleEffectDB` 139 行中 80 行可命中 61 个 `battle_fx` 目录, 留待后续扩容.
5. 品质映射勘误: 宠物 `116001~116004` (谛听/鲲鹏/罗睺/犴祖) 在 `PetsDB` 中品质为 5, 不是原方案假设的 6, 116xxx 段不单独设品质.
6. 灵宠招式数据来源: 工程 58 只宠物在 `PetsDB` 中全部带 `activeSkill` (原作宠物技 ID), 12 只宠技可按原作 ID 参考配置, 不用纯手编.

### 0.4 修订后的五表规模

| 表 | 行数 | 说明 |
| --- | --- | --- |
| `DT_Character` | 16 | 1 主角 + 15 行怪物/Boss (14 套骨骼, `100009` 复用) |
| `DT_Pet` | 12 | 配置项全部齐全口径, 10 已入库骨骼 + 2 可补骨骼 |
| `DT_Trick` | 27 | 3 基础 (普攻/反击/死亡) + 12 主角大招 + 12 宠技 |
| `DT_Occultism` | 51 | 与工程秘术 icon 一一对应 |
| `DT_BattleEffect` | 10 | 与工程特效 Spine 一一对应 |

### 0.5 Spine 骨骼真源审计与扩容上限 (2026-12-03 二次核对)

配置规模: 宠物 84 有效行, 精怪 79, 怪物 350 (Boss 209), 特效 139 行 (fx 目录命中 80), 神通 `MagicDB` 81, 主角外观 `PlayerCharaDB` 618.

关键事实: XDDQ 普通 spine 目录只含 atlas 与 png, 无骨骼数据, 不可直接导入 (`02_pet/spine` 111, `03_spirit/spine` 50, `05_monster/spine` 124, `01_player/spine_battle` 177, `06_common/battle_fx` 61, 全部无 `.skel`). 可播骨骼 (含 `skeleton.skel` 或 `.skel`) 真源与扩容上限:

| 类别 | 本地可播真源 | 套数 | 扩容口径 |
| --- | --- | --- | --- |
| 灵宠 | `XDDQ/art/02_pet/spine_cdn/` (同源原始解包根 `remoteCommonRes/Pets/PetSpine` 94 个 .skel) | 94 | 已用 10 (工程入库) + 2 (115009/115010 待补) = 12, 剩 82 套均无工程 icon |
| 精怪 | `XDDQ/art/03_spirit/spine_cdn/` (同源 `remoteCommonRes/Spirit/SpiritSpine` 49 个 .skel) | 49 | 秘术为被动技不走骨骼演出, 暂无用途 |
| 怪物 | `XDDQ/art/05_monster/spine_cdn/` (39) 与 `spine_cdn_cn/` (26) | 65 套覆盖 58 行配置 (Boss 47) | 已用 14 套, 剩 51 套可扩约 44 行 (Boss 40+) |
| 主角 | 原始解包根 `remoteCommonRes/BattleCharacters/` 110 个 ID 目录均带 skeleton.skel, XDDQ 归档未收录 | 110 | XDDQ `spine_battle` 177 套全无骨骼, 主角换装扩容须从此目录或 CDN 取 |
| 特效 | 无本地真源 (原始解包根无 `bodyTrial_*`), 仅工程已入库 10 套 | 10 | 扩容只能按 `XDDQ/README.md` 的 CDN 直链下载 |

原始解包根 `H:\xundaodaqian\xundaodaqian\assets` 仍在, 共 772 个 `.skel` (UI 动效居多, 战斗类即上表 PetSpine/SpiritSpine/Monsters/BattleCharacters). 老包 `remotePetsFight` 战斗骨骼在本地快照已不存在, 仅存于工程已入库资产, 已入库的 10 宠 + 14 怪 + 10 特效骨骼不可从现有归档重导, 改动前须先备份.

---

## 1. 背景, 目标与架构降熵红线

本方案用于将当前仅支持 1v1 极简普攻, 单帧同步算完并由旧 PNG 序列帧回放的战斗原型, 演进为**高度规整, 极易理解, 极易维护, 低认知负担**的单机实时演算战斗系统, 完整支持:

- 单路径**实时步进演算 + Spine2D 动画事件同步** (1v1 / 2v1 主角+灵宠 vs 怪物 / 2v2 主角+灵宠 vs 敌方+灵宠).
- 完整核心战斗属性集 (四维 + 六维六抗 + 暴伤/增减伤/灵宠增减伤/治疗加成 + HP/护盾/能量大招) 与寻道大千风格对抗判定链.
- 基于少量正交原子效果原语与统一回合制 Buff/DoT 容器的数据驱动技能体系 (主角/灵宠/怪物共用一套规则).
- 规范化四表 (`DT_Monster`, `DT_Pet`, `DT_Skill`, `DT_BattleEffect`) 与 Spine 3.8 -> 4.3 全自动批导流水线.

### 1.1 明确做减法 (本轮主动砍掉的熵源)

| 旧复杂度 / 熵源 | 处置结论 | 降熵收益 |
| --- | --- | --- |
| `BattleFlowComponent` 内 `PlaybackEvents` 回放缓存与 `Capture/Flush/RecordBattleEnd` | **彻底删除**, 改为单路径实时步进 + 实时战斗事件广播 | 消除逻辑与回放两套状态, 消除"单帧打完就 Destroy 单位"的割裂 |
| `WBP_BattleHUD.lua` 内基于旧 PNG 序列帧的伪舞台 (`StageHero/StageAllyPet/StageFoe` + `LungeTimer`) | **退役出战斗舞台**, 舞台交给真实世界 Spine2D 实体, HUD 回归纯 UI 覆盖层 | 视觉真源唯一, Spine 骨骼与技能特效直接落地 |
| `ScenarioBattle::SetupBattleTeams(...)` 17 参数长签名 | **替换为结构化输入** (直接传 `FStartBattleData` 或按 ID 装配辅助方法) | 消除长参数传参错位与同步维护成本 |
| `DT_Monster` 混存 pets/occultisms/players 且夹带 `AttackFrames/StandFrames/ExtraAnims` 序列帧字段 | **正交拆分为四表**, 战斗表彻底清零序列帧字段, 统一走 `SpineTag` | 配置边界清晰, 不再靠 `Category` 字符串硬分支 |
| 参考包 `GameSkillDB.json` 中 1115 种硬编码技能 opcode | **严禁照搬**, 归一化为 8 类正交原子效果原语 + 9 个标准触发时机 | 95% 技能纯数据组合, 彻底消灭"一技一类"的类爆炸 |
| UE GAS 原生 `HasDuration` / `Period` 实时秒数定时器 | **战斗内禁用**, 统一用 `Infinite GE` + 轻量 `ActiveBuffs` 回合/行动计数 | 100% 确定性, 免疫暂停, 倍速与动画时长漂移 |

### 1.2 不可突破的架构不变量

1. **单向依赖**: `Base/` 绝不 `#include` `Gameplay/`, `Z_Editor/` 或 `Lua/`. `Unit` 与 `BattleComponent` 仍只通过 `FCleanSoftTissueUnitActionHandler` 单播委托交互.
2. **Spine 插件隔离**: 全工程只有 `UCleanSoftTissueUnitVisualComponent` 接触 `SpinePlugin` 头文件 (新增 `BattleVfxActor` 若放 `Gameplay/Battle`, 应通过复用 `UCleanSoftTissueUnitVisualComponent` 播放特效骨骼, 避免在 `Gameplay/` 直接引入 Spine 头文件!).
3. **热路径复杂度**: 行动标签查找, 属性读取, Buff 索引与数据表行缓存全部保持 `O(1)`.
4. **蓝图只做配置, 不写逻辑**: 所有战斗流程, 数值结算与表现调度均在 C++ / Lua 明确分层实现.
5. **权限门守卫**: 未切换权限前严禁改动 `NO` 节点; 仅需解锁最小集合的 2 个 `NO` 节点并新登记少量核心节点 (见第 9 节).

---

## 2. 全景架构与模块分层

```mermaid
flowchart TD
    subgraph CFG["配置真源层 (Game/Content/Data)"]
        DTM["DT_Monster (怪物/Boss)"]
        DTP["DT_Pet (灵宠)"]
        DTS["DT_Skill (原子效果技能)"]
        DTE["DT_BattleEffect (Spine特效)"]
        DAR["DA_BattleSpineRegistry (NO, 只读复用)"]
    end

    subgraph BASE["Base 层 (跨玩法通用, 零 Gameplay 依赖)"]
        UNIT["ACleanSoftTissueUnit / Character / Pet"]
        ASC["UCleanSoftTissueAbilitySystemComponent (纯属性与GE叠加器)"]
        VIS["UCleanSoftTissueUnitVisualComponent (唯一Spine边界: 语义动画 + show事件 + 倍速)"]
        UNIT --> ASC
        UNIT --> VIS
        UNIT --> DAR
    end

    subgraph BATTLE["Gameplay/Battle 核心层"]
        SCEN["ACleanSoftTissueScenarioBattle (开战/结战/输入装配/结果接收/舞台开关)"]
        FLOW["UCleanSoftTissueBattleFlowComponent (无阵营队列 / 回合时钟 / 单位真源 / 正交相机 / 倍速暂停)"]
        BCOMP["UCleanSoftTissueBattleComponent (单位宿主机: SkillExecutor / GA授技 / 入队与大招路由 / 回合响应 / Buffs)"]
        EXEC["UCleanSoftTissueBattleSkillExecutor (SkillTag FindKey / 六维判定 / 原子效果 -> GE与EffectActor)"]
        VFX["ACleanSoftTissueBattleEffectActor (按需查DT_BattleEffect + DA_BattleSpineRegistry / 订阅倍速)"]
        GA["4个通用GA (Attack / ActiveSkill / PetAction / Death)"]
        GE["3个通用GE (DamageGE+Exec / HealShieldGE / BuffStatGE)"]
        ATTR["UCleanSoftTissueBattleAttributeSet (四维+六维六抗+增减伤+HP/盾/能)"]

        SCEN --> FLOW
        FLOW -- "仅传无阵营 SkillTag" --> UNIT
        UNIT -. "ActionHandler 委托" .-> BCOMP
        BCOMP -. "OnBattleRoundChanged" .- FLOW
        BCOMP --> GA
        BCOMP --> ATTR
        BCOMP --> EXEC
        GA --> EXEC
        GA --> VIS
        EXEC --> GE
        EXEC --> VFX
        GE --> ATTR
    end

    subgraph UI["表现与交互层 (Lua)"]
        DATA["Lua/common/data.lua (四表读取与阵容拼装)"]
        HUD["WBP_BattleHUD.lua (纯UI覆盖层: 血条/能量/Buff/飘字/序轴/倍速/暂停)"]
        PREP["PageBattlePrep.lua (支持 2v1 与 2v2 布阵)"]
        PREP --> DATA
        DATA --> SCEN
        FLOW -. "实时战斗事件广播" .-> HUD
    end

    CFG --> DATA
    CFG --> SCEN
    CFG --> EXEC
```

### 2.1 模块职责一页速览 (零理解负担清单)

整个战斗系统只需要记住 **6 个核心职责块**:

1. **`ACleanSoftTissueScenarioBattle` (极简玩法入口)**: 仅负责 `BeginBattle()`, `FinishBattle()`, 阵容/数值装配输入, 接收战斗结果 (`ReceiveBattleResult` / `GetLastBattleResult`) 及通知 `FlowComponent` 开关舞台.
2. **`UCleanSoftTissueBattleFlowComponent` (纯流程队列, 相机与表现中枢)**:
   - 持有 `TMap<EBattleTeam, FBattleUnitGroup> BattleUnits` (每方 `Character + 可选 Pet`), 不感知 GA, GE, 技能表, 特效或 Spine.
   - 维护**速度路程行动队列** (`RemainingTime = 10000 / Speed`, 直接收容无阵营前缀的 `ActionTag`) 与正交舞台相机 (`InitializeStage` / `TickStage` / `ShutdownStage`), 以及倍速/暂停控制 (`SetBattlePlaybackRate` / `SetBattlePaused` / `OnBattlePlaybackChanged`).
   - 推进回合时仅广播 `OnBattleRoundChanged(Round, MaxRound)` 与 `OnBattleStarted` / `OnBattleActionStarted` / `OnBattleFeedback` / `OnBattleResultReturned`.
3. **`UCleanSoftTissueBattleComponent` (单位自驱战斗胶囊)**: 挂在每个参战 `Character` 与 `Pet` 上, 独立承接:
   - 各自独立的 `UCleanSoftTissueBattleSkillExecutor` 与按 `DT_Skill::AbilityClass` (或继承树匹配) 授予的 `BattleAbilityHandlesByTag` (`O(1)` 句柄表).
   - **全部入队与激活路由**: 初始入队 (`QueueInitialBattleAction`), 速度续排 (`QueueNextBattleAction`), 立即插队 (`QueueImmediateAction`, 死亡/灵宠/反击/追加行动), 以及在激活阶段满能量时把普攻路由到大招 (`TryActivateBattleAbilityByTag`).
   - 订阅 `FlowComponent->OnBattleRoundChanged`, 自主完成 `RoundStart` Buff/DoT 结算, 开场/回合触发器派发与伴生灵宠间隔入队.
4. **`UCleanSoftTissueBattleSkillExecutor` + `ACleanSoftTissueBattleEffectActor` (按需查表与 GE/特效派发)**:
   - 直接用无阵营 `SkillTag` 作为 `DT_Skill` FindKey (兼容旧数字 ID), 从每个 `FBattleAtomicEffectSpec::GameplayEffectClass` 读取并施加对应 GE (`DamageGE` / `HealShieldGE` / `BuffStatGE`).
   - 特效直接调用 `ACleanSoftTissueBattleEffectActor::SpawnBattleEffectById` 按需读取 `DT_BattleEffect` 与 `DA_BattleSpineRegistry`, 并订阅 `FlowComponent->OnBattlePlaybackChanged` 自动同步倍速与暂停.
5. **4 个通用 GA + 3 个通用 GE (GAS 极简底座)**:
   - GA: `BattleAttackGA` (普攻含连击与反击), `BattleActiveSkillGA` (满能量主动技), `BattlePetActionGA` (伴生灵宠主动技), `BattleDeathGA` (死亡动作与胜负收口).
   - GE: `BattleDamageGE` (Instant + `DamageExec`), `BattleHealShieldGE` (Instant, 处理治疗/吸血/加盾/改能量), `BattleBuffStatGE` (Infinite, 负责所有属性增减益与状态 Tag).
6. **表现边界 (`UCleanSoftTissueUnitVisualComponent` + `WBP_BattleHUD.lua`)**:
   - `UnitVisualComponent` 新增**语义动画槽位解析** (`Idle/Attack/Skill/Hit/Death/Run`), **`OnAnimationEvent` (透出 Spine 内嵌 `show` 命中事件)**, 以及 `SetPlaybackRate(float)` 倍速同步.
   - `WBP_BattleHUD.lua` 彻底移除假 PNG 舞台与 `PlaybackEvents` 步进播放器, 改为纯 UI 订阅实时战斗事件.

---

## 3. 单机实时演算主循环与 2v1 / 2v2 规范

### 3.1 调度底盘 (严格沿用本项目速度路程队列)

1. **常量约定**: `RoundDistance = 10000.0f`, `MaxRoundLimit = 30` (可按战斗输入在 `[1, 30]` 配置).
2. **开战初始化 (`TryStartBattle`)**:
   - 生成双方单位: 每方必有 `Character` (`bTargetable=true`, `bTriggersSettlementOnDeath=true`); 若配置了有效 `PetId`, 同阵营生成伴生 `ACleanSoftTissuePet` (`bTargetable=false`, `bTriggersSettlementOnDeath=false`, 朝向与主人一致, 站在主人侧后方偏移位).
   - 宠物基础三维加成 (`AttackBonus / DefenseBonus / MaxHpBonus`) 在开战装配阶段并入主人初始战斗属性面板; 宠物技能结算时直接读取同阵营 `Character` 的当前 `Attack`.
   - 仅将双方 `Character` 的普攻按 `RemainingTime = 10000 / Speed` 入队 (伴生灵宠不走速度路程, 改由回合边界按间隔回合触发).
   - 广播 `OnBattleStarted`, 设置 `CurrentRound = 1`, 执行 `HandleRoundStarted(1)` (触发双方开场被动 `OnBattleStart` -> 回合头 `OnRoundStart` -> 若存在间隔为 1 回合的灵宠如蜂翁/青龙, 立刻排入本回合队列).
   - 调用 `ExecuteNextActionQueue()` 启动实时步进.
3. **跨回合边界 (`CurrentDistance > CurrentRound * 10000`)**:
   - 每次取出队头行动时, 按现有规则推进 `CurrentDistance += ActionTime * ActionSpeed`, 并扣减队列中其他条目的 `RemainingTime`.
   - 当 `CurrentDistance` 跨过 `CurrentRound * 10000 + Epsilon` 时:
     1. `CurrentRound++`; 若 `CurrentRound > MaxRound`, 触发超时结算 (`EBattleEndReason::Timeout`, 敌方胜).
     2. 广播 `OnBattleRoundChanged(CurrentRound, MaxRound)`.
     3. 同步触发 `HandleRoundStarted(CurrentRound)`:
        - 对双方存活 `Character` 执行 `TickBuffs(RoundStart)` (结算 DoT / HoT, 递减回合计数, 到期卸载 `Infinite GE`); 若 DoT 致死, 死亡 GA 自动以 `bImmediately=true` 插队并立即进入死亡结算.
        - 派发 `OnRoundStart` 触发器.
        - 检查双方伴生灵宠: 若 `Pet.IntervalRounds > 0 && (CurrentRound % Pet.IntervalRounds == 0)`, 将该灵宠的主动技以高优先级 (`bImmediately = true`, 按双方主角当前速度决定先我后敌或高速先手) 入队.
     4. 注意时序安全: 若 `HandleRoundStarted` 插入了立即行动 (死亡或灵宠出手), 本次先执行刚插队的最高优先级行动, 原被推后的主角行动保留 `RemainingTime = 0` 紧随其后, 绝不丢动作.
4. **主动行动与实时动画同步 (`show` 事件帧驱动)**:

```mermaid
sequenceDiagram
    participant Flow as BattleFlowComponent
    participant Unit as ACleanSoftTissueUnit
    participant Vis as UnitVisualComponent
    participant GA as BattleGA (Attack/Skill/Pet)
    participant Exec as BattleSkillExecutor
    participant HUD as WBP_BattleHUD (Lua)

    Flow->>Unit: ExecuteActionByTag(ActionTag)
    Unit->>GA: ActionHandler -> TryActivateBattleAbilityByTag
    GA->>GA: 检查存活 / 眩晕(Battle.State.Stunned)
    alt 被眩晕
        GA->>HUD: 广播 SkipByStun 事件, 消耗1层眩晕
        GA->>Flow: 重算下次入队(10000/Speed) & BattleActionFinished
    else 正常出手
        GA->>HUD: 广播 OnBattleActionStarted
        GA->>Vis: PlaySemanticAnimation(Attack or Skill, loop=false)
        Note over Vis: 若无Spine骨骼或动画无show事件, 立即同步触发保底落地
        Vis-->>GA: OnAnimationEvent("show") [打击帧 0.5~0.6s]
        GA->>Exec: ResolveHit / ExecuteSkillEffects (GAS GE 结算)
        Exec->>Vis: 受击方 PlaySemanticAnimation(Hit) + 播放 Spine 特效
        Exec->>HUD: 广播 OnBattleActionFeedback (伤害/暴击/闪避/吸血/护盾/血量/能量)
        Vis-->>GA: OnAnimationFinished
        alt 触发连击且未达5击且双方存活
            GA->>Vis: 续播下一段 Attack 动画 (回到 show 帧循环)
        else 本次出手完毕
            GA->>Exec: 检查受击方反击判定 (成立则 Enemy 反击行动 bImmediately=true 插队)
            GA->>Flow: 主角按当前 Speed 重算下次入队 (灵宠不重算) & BattleActionFinished
        end
    end
```

5. **单位存活生命周期与终局定格 (关键修正)**:
   - 旧实现在 `ReturnBattleResult` 中立刻调用 `ClearPreviousBattle()` 销毁双方 Spine Actor, 导致死亡动画与结算界面出现时场上瞬间变空.
   - **新规范**: 终局结算 (`ReturnBattleResult`) 仅停止排程 (`bBattleStart = false`), 保留场上双方单位供 `BattleDeathGA` 播完 `die` 动画并定格末帧, 配合结算弹窗展示; 直到**再次 `TryStartBattle` 或退出玩法 `OnExit`** 时才调用 `ClearPreviousBattle()` 销毁旧单位.

### 3.2 2v1 与 2v2 统一阵位与编排

- **数据结构复用**: 继续使用权限 `NO` 的 `FBattleUnitGroup { Character, Pet }` 与 `TMap<EBattleTeam, FBattleUnitGroup> BattleUnits`, 零结构改动即可统一覆盖:
  - **1v1**: `Myself.Character` vs `Enemy.Character` (`Pet = nullptr`)
  - **2v1**: `Myself.Character + Myself.Pet` vs `Enemy.Character` (`Enemy.Pet = nullptr`)
  - **2v2**: `Myself.Character + Myself.Pet` vs `Enemy.Character + Enemy.Pet`
- **舞台站位与朝向 (由 `ScenarioBattle` 配置 4 个 2D 坐标槽位)**:
  - 我方主角: 左侧前排, `Facing = Right`; 我方灵宠: 左侧后上方伴飞/伴随位, `Facing = Right`.
  - 敌方怪物/主角: 右侧前排, `Facing = Left`; 敌方灵宠: 右侧后上方伴随位, `Facing = Left`.
- **伴生灵宠统一规则**:
  - `bTargetable = false`, `bTriggersBattleSettlementOnDeath = false`, 无血条, 不可被任何敌方单体技能选中, 不受 AoE 伤害.
  - 技能伤害/治疗基数读取同阵营 `Character` 的当前 `Attack` (带 Buff 聚合值), 并叠加主人的 `PetDamageBonus` 与敌方的 `PetDamageReduction`.
  - 灵宠行动标签归一化纳入 `CleanSoftTissueBattleGameplayTags`:
    - `Pet.Base.Active` -> `Myself.Pet.Base.Active` / `Enemy.Pet.Base.Active`.
  - 角色主动大招与反击标签同样按统一前缀生成:
    - `Character.Base.Skill` -> `Myself.Character.Base.Skill` / `Enemy.Character.Base.Skill`
    - `Character.Base.Counter` -> `Myself.Character.Base.Counter` / `Enemy.Character.Base.Counter`

---

## 4. 核心战斗属性体系, 数值公式与判定链

### 4.1 统一万分比口径

全系统所有概率, 抗性, 增减伤倍率统一采用 **万分比 (`10000 = 100%`)** 表示 (例: `2500` 表示 `25%`), 避免小数与百分比口径混用.

### 4.2 `UCleanSoftTissueBattleAttributeSet` 完整属性清单 (25 个持久属性 + 2 个瞬态结算入口)

| 分组 | 属性名 (C++ Property) | 含义 | 默认值 / 单位 |
| --- | --- | --- | --- |
| 基础四维 | `Attack`, `Defense`, `MaxHP`, `Speed` | 攻击, 防御, 最大生命, 速度 | 实数 (`Speed >= 1`) |
| 动态资源 | `HP`, `Shield`, `Energy`, `MaxEnergy` | 当前生命, 当前护盾, 当前能量, 能量上限 | `MaxEnergy = 10000` |
| 六大战斗属性 | `Crit`, `Combo`, `Dodge`, `Counter`, `Stun`, `LifeSteal` | 暴击, 连击, 闪避, 反击, 击晕, 吸血 | 万分比 (`0`) |
| 六大对应抗性 | `AntiCrit`, `AntiCombo`, `AntiDodge`, `AntiCounter`, `AntiStun`, `AntiLifeSteal` | 抗暴, 抗连击, 抗闪避, 抗反击, 抗击晕, 抗吸血 | 万分比 (`0`) |
| 伤害与治疗修正 | `CritDamageBonus`, `CritDamageReduction` | 爆伤加成, 爆伤减免 (基础暴伤 `15000` 即 1.5x) | 万分比 (`0`) |
| 伤害与治疗修正 | `FinalDamageBonus`, `FinalDamageReduction` | 最终增伤, 最终减伤 | 万分比 (`0`) |
| 伤害与治疗修正 | `PetDamageBonus`, `PetDamageReduction` | 灵兽增伤, 灵兽减伤 | 万分比 (`0`) |
| 伤害与治疗修正 | `HealBonus` | 治疗加成 (可正可负, 兼容弱化治疗 Debuff) | 万分比 (`0`) |
| 瞬态入口 (Meta) | `IncomingDamage`, `IncomingHeal` | 伤害与治疗结算出口 (由 `PostGameplayEffectExecute` 消费并清零) | 瞬态实数 |

### 4.3 确定性对抗判定链路 (对齐 draw.io 核心顺序)

单次主角普通攻击 (或反击) 的每次命中判定按固定顺序执行:

1. **有效概率净值**: `EffectiveRate = Clamp(Attacker.Stat - Defender.AntiStat, 0, 10000)` (均由统一 `FRandomStream` 掷点, 传入可控 Seed 后 100% 可复现, 便于自动化测试!).
2. **暴击优先于闪避** (还原 draw.io 逆向结论):
   - 先判 `Crit`: 若暴击成立, **直接跳过闪避判定**, 必定命中.
   - 未暴击时再判 `Dodge`: 若闪避成立, 本击 `MISS` (不造成伤害, 仍触发攻击方充能与 `OnDodge` 触发器, 直接进入反击/连击判定).
3. **伤害计算公式 (`UCleanSoftTissueBattleDamageExec`)**:
   - **基础乘法防御公式 (保留本项目平滑曲线)**:
     $$BaseDamage = Attack \times \frac{SkillMultiplier}{10000} \times \frac{K}{K + \max(0, Defense)}$$
     其中默认常数 $K = 61500$, 技能倍率 `SkillMultiplier` 以万分比传入 (`10000` = 100%, 转换自旧表千分比时乘 10).
   - **暴击乘区**: 若暴击, 乘以 $\max(1.0, 1.5 + (CritDamageBonus - Target.CritDamageReduction) / 10000)$.
   - **最终增减伤乘区**: 乘以 $\max(0.1, 1.0 + FinalDamageBonus / 10000) \times \max(0.1, 1.0 - Target.FinalDamageReduction / 10000)$.
   - **灵兽乘区** (仅来源为灵宠技能时追加): 乘以 $\max(0.1, 1.0 + (Owner.PetDamageBonus - Target.PetDamageReduction) / 10000)$.
   - **保底伤害**: `FinalDamage = max(1, Floor(Damage))`.
4. **护盾优先吸收与扣血 (`PostGameplayEffectExecute`)**:
   - 先从 `Shield` 扣除 `Absorbed = min(Shield, IncomingDamage)`, 余量 `HpLoss = IncomingDamage - Absorbed` 扣除 `HP`.
   - 若 `HP` 首次从 `> 0` 降到 `<= 0`, 触发 `OnUnitDied` -> 死亡 GA 立即插队.
5. **吸血结算**: 若命中且 `HpLoss > 0`, 有效吸血率 `EffLifeSteal = Clamp(LifeSteal - Target.AntiLifeSteal, 0, 10000)`, 立即对攻方结算 `Heal = HpLoss * EffLifeSteal / 10000 * (1 + HealBonus / 10000)`.
6. **击晕判定**: 若命中且目标存活, 按 `EffStun = Clamp(Stun - Target.AntiStun, 0, 10000)` 掷点; 成立则给目标施加 `Battle.State.Stunned` Buff (`TickTiming = OwnerAction`, `RemainingCount = 1`).
7. **能量充能与大招升级规则** (对齐 draw.io):
   - **反击豁免**: 反击行动 (`Character.Base.Counter`) **不充能, 不耗能**, 且**不触发对方的二次反击** (杜绝死循环).
   - **攻方充能**: 每次普攻出手 (含 MISS) 充能 `min(2000, MaxEnergy - Energy)`.
   - **受击方充能**: 每次受击掉血 (含灵宠伤害) 充能 `min(5000, round(HpLoss / MaxHP * 5000))`.
   - **满能释放大招**: 主角轮到自己正常行动时, 若 `Energy >= MaxEnergy` 且配置了主动大招 `ActiveSkillId > 0`, 本次行动自动路由为 `Character.Base.Skill` (消耗全部能量 `Energy = 0`, 本次大招不充能); 若满能量时被眩晕, 跳过本次行动且保留能量至下次出手.
8. **连击衰减链 (单次出手最多 5 击)**:
   - 仅非反击的普攻首击初始化连击池 `ComboChance = Clamp(Combo - Target.AntiCombo, 0, 10000)`.
   - 当前击播完 `OnAnimationFinished` 后, 若双方存活且 `HitCount < 5` 且掷点命中 `ComboChance`, 将 `ComboChance /= 2`, `HitCount++`, 触发 `OnCombo` 并继续播放下一击.
9. **反击插队**:
   - 当主角一次正常出手 (单击或连击全部结束) 完毕且受击方存活且未被眩晕时, 按 `EffCounter = Clamp(Target.Counter - Attacker.AntiCounter, 0, 10000)` 掷点; 成立则由受击方向 `BattleFlowComponent` 插入一条 `bImmediately = true` 的 `Character.Base.Counter` 行动.

---

## 5. 技能原子效果原语与回合制 Buff/DoT 设计

### 5.1 为什么彻底放弃 1115 种硬编码 opcode

参考包 `GameSkillDB.json` 把不同玩法和每只宠物的变体硬写成 1115 个 `type` 编号. 本项目将其正交分解为 **8 类原子效果原语 + 可选条件前置 + 9 个标准触发时机**, 实测可 100% 覆盖全部主力灵宠 (灵狐/山猿/封豨/蜂翁/白泽/狌狌/应龙/九尾狐/青龙/白虎/朱雀/玄武等) 与常规主角/怪物主被动技能.

### 5.2 原子效果枚举 (`EBattleAtomicEffectType`)

| 原语类型 | 作用对象 | 核心参数 (`FBattleAtomicEffectSpec`) | 底层执行出口 |
| --- | --- | --- | --- |
| `DirectDamage` | 敌方主角 | `MultiplierBps` (倍率万分比), `ScaleStat` (攻/主攻/目标最大血), `bIsPetDamage`, `bCanCrit`, `bIgnoreDodge` | `BattleDamageGE` |
| `Heal` | 己方主角 | `MultiplierBps`, `ScaleStat` (自身攻/主人攻/自身最大血) | `BattleHealShieldGE` |
| `AddShield` | 己方主角 | `MultiplierBps`, `ScaleStat` | `BattleHealShieldGE` |
| `ModifyEnergy` | 己方/敌方主角 | `FlatValue` (正充能 / 负扣能) | `BattleHealShieldGE` |
| `ApplyStatBuff` | 己方/敌方主角 | `BuffId`, `TargetAttribute`, `ModifierOp` (加固定/加万分比), `Magnitude`, `Duration`, `TickTiming`, `MaxStacks`, `RefreshPolicy` | `BattleBuffStatGE` + `ActiveBuffs` |
| `ApplyControl` | 敌方主角 | `BuffId`, `StateTag` (如 `Battle.State.Stunned`), `Duration`, `TickTiming` (`OwnerAction` 或 `RoundStart`), `bExtendIfPresent` (支持朱雀延长眩晕!) | `BattleBuffStatGE` + `ActiveBuffs` |
| `ApplyDot` | 敌方/己方主角 | `BuffId`, `DotEffectType` (DoT 伤害 / HoT 治疗), `MultiplierBps`, `ScaleStat`, `Duration`, `MaxStacks` | `BattleBuffStatGE` + `ActiveBuffs` |
| `GrantExtraAction` | 己方灵宠/主角 | `ExtraActionTag` (如命令灵宠立即出手 `Pet.Base.Active`), `ProcChanceBps` | `BattleFlowComponent::AddActionQueue(bImmediately=true)` |

每个 `FBattleAtomicEffectSpec` 附带极简前置条件 `Condition` (`None`, `TargetHasTag` 如目标已眩晕, `SelfHpBelowPct`, `TargetHpBelowPct`) 与独立触发概率 `ChanceBps` (`10000` = 必发), 以及可选的 `BonusMultiplierIfConditionMet` (一条规则即可无代码表达朱雀"目标已眩晕则伤害提升并延长眩晕").

### 5.3 标准触发时机 (`EBattleTriggerTiming`)

1. `ActiveCast` (主动释放: 主角大招 / 灵宠按间隔出手)
2. `OnBattleStart` (第 1 回合开场)
3. `OnRoundStart` (每回合开始)
4. `OnBeforeAttack` (出手攻击前)
5. `OnHit` (攻击命中后)
6. `OnCrit` (暴击时)
7. `OnDodge` (闪避时)
8. `OnDamaged` (受击扣血后)
9. `OnHpBelowThreshold` (血线首次低于阈值, 如 `< 30%`, 天然为未来精怪/Boss 狂暴留好标准插槽)

### 5.4 回合制 Buff 与 DoT 的 GAS 实现规范 (3 个通用 GE, 零真实秒数坑)

1. **绝不使用 GAS `HasDuration` / `Period`**: 战斗时间轴的唯一真源是 `CurrentRound` 与单位出手次数.
2. **属性与状态 Tag 交给 `BattleBuffStatGE` (`Infinite`)**:
   - 施加 Buff 时, 按 `TargetAttribute` 与 `ModifierOp` 动态构造 `SetByCaller` Spec 并通过 `ASC->ApplyGameplayEffectSpecToSelf(...)` 拿到 `FActiveGameplayEffectHandle`.
   - 所有属性聚合与状态查询 (`ASC->HasMatchingGameplayTag(Battle.State.Stunned)`) 100% 复用 UE GAS 原生能力.
3. **寿命与 DoT 结算交给 `UCleanSoftTissueBattleComponent::ActiveBuffs`**:
   - 结构体 `FBattleBuffInstance`: `{ BuffId, SourceTeam, ActiveGEHandle, RemainingCount, TickTiming, StackCount, MaxStacks, bIsDot, DotDamageSnapshot, StateTag }`.
   - **叠层与刷新**: 同 `BuffId` 再次施加时, 若 `MaxStacks > 1` 且未满层则 `StackCount++` 并更新 GE 幅度 (先移旧句柄再挂汇总新句柄或更新 StackCount, 保证幅度精确且零泄漏); `Duration == 999` 表示常驻至战斗结束, 不递减.
   - **回合头结算 (`TickBuffs(RoundStart)`)**:
     - 若 `bIsDot == true`, 现场构造一条 `BattleDamageGE` (或 `BattleHealShieldGE`) Instant Spec 走同一套护盾/扣血/死亡/飘字管线.
     - 若 `RemainingCount != 999`, 执行 `RemainingCount--`; 归零则调用 `ASC->RemoveActiveGameplayEffect(ActiveGEHandle)` 并移除条目, 广播 `OnBattleBuffChanged`.
   - **按行动结算 (`TickBuffs(OwnerAction)`)**: 单位出手/被眩晕跳过后统一扣减 `OwnerAction` 类 Buff 并卸载到期句柄.
4. **Lua 特殊技能扩展口 (克制留口)**:
   - `FSkillConfigRow` 预留 `FName CustomLuaHandler` (默认空). 若非空, `SkillExecutor` 在执行完数据表原子效果后转发一次可选 Lua 扩展钩子 (`Gameplay.Battle.OnCustomSkillEffect`), 保持 C++ 零特判且不破坏单向解耦.

---

## 6. 规范化四表 Schema 与资源管线

### 6.1 四张正交 UE DataTable (`Game/Content/Data/`)

旧 `DT_Monster` 彻底去除 `AttackFrames / Attack2Frames / RunFrames / StandFrames / ExtraAnims / Category` 序列帧字段, 重塑为四张正交表 (C++ 行定义位于 `Public/Gameplay/CleanSoftTissueConfigRows.h` 或拆到 `Public/Gameplay/Config/CleanSoftTissueConfigRows.h`):

#### 表 1: `DT_Monster` (`FMonsterConfigRow` - 怪物与 Boss 配置)

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `MonsterID` | `int32` | 怪物主键 ID (如 `100001`, Boss `101001`) |
| `DisplayName` | `FString` | 中文显示名 (由 `LanguageWordDB` XOR `0x1040` 解码) |
| `Quality` | `int32` | 品质等级 |
| `bIsBoss` | `bool` | 是否 Boss |
| `SpineTag` | `FGameplayTag` | 查 `DA_BattleSpineRegistry` 的骨骼标签 (如 `Unit.Spine.Monster.M1000090`) |
| `PortraitPath` | `FString` | 头像/立绘路径 (供选关/HUD 头像展示) |
| `VisualScale` | `float` | 舞台体型缩放 (默认 `1.0`) |
| `Attributes` | `FBattleAttributeValues` | 完整战斗面板 (攻防血速 + 六维 + 六抗 + 增减伤, 结构体复用零重复字段!) |
| `NormalAttackSkillID` | `int32` | 普攻技能 ID (含普攻特效配置) |
| `ActiveSkillID` | `int32` | 满能量主动大招 ID (`0` = 无大招) |
| `PassiveSkillIDs` | `TArray<int32>` | 被动/开场/血线触发技能 ID 列表 |
| `DefaultPetID` | `int32` | 可选默认伴生灵宠 ID (`0` = 2v1 单怪, `> 0` = 2v2 敌方带宠) |

#### 表 2: `DT_Pet` (`FPetConfigRow` - 灵宠独立配置)

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `PetID` | `int32` | 灵宠主键 ID (如 `111001` 灵狐) |
| `DisplayName` | `FString` | 中文显示名 |
| `Quality` | `int32` | 品质等级 (1~5) |
| `SpineTag` | `FGameplayTag` | 骨骼标签 (如 `Unit.Spine.Pet.P1110010`) |
| `PortraitPath` | `FString` | 头像路径 (`Art/icons/pets/{id}.png`) |
| `VisualScale` | `float` | 舞台缩放 |
| `BonusAttack` / `BonusDefense` / `BonusMaxHP` | `double` | 出战时并入主人面板的基础属性加成 |
| `ActiveSkillID` | `int32` | 灵宠主动技能 ID (关联 `DT_Skill`) |
| `ActionIntervalRounds` | `int32` | 出手间隔回合数 (如 `1 / 2 / 3 / 4 / 5`, 对齐 `PetsDB` 技能 `params[1]`) |
| `PassiveSkillIDs` | `TArray<int32>` | 灵宠协作被动技能 ID 列表 |

#### 表 3: `DT_Skill` (`FSkillConfigRow` - 主角/灵宠/怪物共用统一技能表)

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `SkillID` | `int32` | 技能主键 ID |
| `DisplayName` / `Description` | `FString` | 名称与说明 |
| `Category` | `EBattleSkillCategory` | `NormalAttack / ActiveUlt / PetActive / PassiveTrigger` |
| `TriggerTiming` | `EBattleTriggerTiming` | 触发时机 (`ActiveCast / OnBattleStart / OnRoundStart / ...`) |
| `EnergyCost` | `int32` | 能量消耗 (大招默认 `10000`, 其余 `0`) |
| `CooldownRounds` | `int32` | 冷却或间隔回合数 |
| `MaxTriggerCount` | `int32` | 单场最大触发次数 (`0` = 不限, 如血线技配 `1`) |
| `AnimationSlot` | `ECleanSoftTissueUnitAnimSlot` | 释放动作语义槽位 (`Attack / Skill`) |
| `CastEffectID` / `ProjectileEffectID` / `HitEffectID` | `int32` | 施法/弹道/受击特效 ID (关联 `DT_BattleEffect`) |
| `AtomicEffects` | `TArray<FBattleAtomicEffectSpec>` | 原子效果组合数组 (纯数据驱动核心) |
| `CustomLuaHandler` | `FName` | 可选特殊技 Lua 扩展钩子名 (默认 `None`) |

#### 表 4: `DT_BattleEffect` (`FBattleEffectConfigRow` - 战斗 Spine 特效配置)

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `EffectID` | `int32` | 特效主键 ID |
| `EffectKey` | `FName` | 逻辑键名 (如 `fx_fireball`, `fx_fire_hit`, `fx_magic_shield`) |
| `SpineTag` | `FGameplayTag` | 复用 `DA_BattleSpineRegistry` 映射特效 Spine4.3 资产 (`Unit.Spine.Effect.*`) |
| `AttachType` | `EBattleEffectAttachType` | `Caster / Target / Projectile / FullScreen / BuffLoop` |
| `Offset` | `FVector2D` | 相对挂点偏移 |
| `Scale` | `float` | 播放缩放 |
| `MoveSpeed` | `float` | 弹道飞行速度 (`AttachType == Projectile` 时生效) |
| `AnimationName` | `FName` | 播放动画名 (默认 `idle`) |
| `DurationSeconds` | `float` | 兜底最大寿命秒数 (`0` 表示按动画播完销毁) |

### 6.2 语义动画槽位归一 (解决不同骨骼命名差异)

实测桌面包与仓库已有 Spine 动画名存在两套命名 (`monsters_spine`: `stand/attack01/attack02/hit/die/run`; `pets_spine`: `stand/attack/skill/run`; `player_140501`: `idle/attack/dead`).

在 `UCleanSoftTissueUnitVisualComponent` (已有 `YES` 权限) 新增统一的语义播放入口 `PlaySemanticAnimation(ECleanSoftTissueUnitAnimSlot Slot, bool bLoop)`:

| 语义槽位 | 依次探测候选动画名 (命中即播) | 缺失回退行为 |
| --- | --- | --- |
| `Idle` | `idle` -> `stand` | 静默跳过 |
| `Attack` | `attack` -> `attack01` -> `skill` | 立刻广播 `OnAnimationEvent("show")` 与 `OnAnimationFinished` |
| `Skill` | `skill` -> `attack02` -> `attack01` -> `attack` | 同上 |
| `Hit` | `hit` -> `beAtk` | 立刻广播 `OnAnimationFinished` (灵宠无 hit 不会报错) |
| `Death` | `dead` -> `die` | 播完定格末帧; 缺失则立刻广播完成 |
| `Run` | `run` -> `move` | 静默跳过 |

同时 `UCleanSoftTissueUnitVisualComponent` 绑定 `USpineSkeletonAnimationComponent::AnimationEvent` 动态委托, 对外透出纯语义多播委托 `OnAnimationEvent(FName EventName)` (零 Spine 类型泄漏), 并提供 `SetPlaybackRate(float Rate)` 同步战斗倍速.

### 6.3 桌面资源包全自动转 4.3 与批导流水线

新建仓库工具脚本 `Game/Scripts/import_xddq_battle_pack.py` (严禁硬编码盘符, 统一接收 `--pack-dir` 与 `--mode starter|all`):

1. **名称解码**: 对 `LanguageWordDB.json` 执行 `chr(ord(c) ^ 0x1040)` (`ord(c) >= 0x1040`), 生成无损中文名称与描述字典.
2. **Spine 3.8 -> 4.3 转换**: 复用已有 `Game/Scripts/convert_spine38_to_43.py`, 批量输出至临时目录 `Game/Saved/ImportStaging/spine43/<category>/<asset_id>/` (不入库过程产物), 命名严格对齐 `CleanSoftTissueAssetSetupCommandlet` 约定 (`<id>-atlas.atlas`, `<id>-data.json`, `<id>.png`).
3. **四表 CSV/JSON 生成**: 生成 `DT_Monster_Import.csv`, `DT_Pet_Import.csv`, `DT_Skill_Import.csv`, `DT_BattleEffect_Import.csv` 及 `DefaultGameplayTags.ini` 增补 Tag 列表 (`Unit.Spine.Monster.*`, `Unit.Spine.Pet.*`, `Unit.Spine.Effect.*`).
4. **UE 无头灌库 Commandlet**: 扩展现有 `UCleanSoftTissueAssetSetupCommandlet` (已有 `YES` 权限) 新增 `-ImportBattlePack` 模式, 一键完成:
   - 自动导入转换后的 Spine 4.3 资产到 `/Game/Art/spines/monsters/`, `/Game/Art/spines/pets/`, `/Game/Art/spines/effects/`.
   - 自动写入/更新 `/Game/Data/DA_BattleSpineRegistry.DA_BattleSpineRegistry`.
   - 自动重建并保存 `/Game/Data/DT_Monster`, `DT_Pet`, `DT_Skill`, `DT_BattleEffect`.

---

## 7. 首批精选样板清单 (已核实包内真实文件)

全部文件均已核实真实存在于桌面包中且携带 `show` 命中事件帧, 覆盖伤害, 治疗, 眩晕, 增攻, 减防, 叠层, 1~5 回合间隔及普通怪/Boss/2v1/2v2 全部测试场景:

### 7.1 精选 10 只灵宠 (`pets_spine/`)

| PetID | 名称 | 品质 | 源文件 (`.skel`) | 间隔回合 | 映射后的原子效果组合 |
| --- | --- | --- | --- | --- | --- |
| `111001` | 灵狐 | 1 | `remotePetsFight_1110010.skel` | 3 | `DirectDamage(6000主攻)` + 主角 `ApplyStatBuff(Attack +2000bps, 1回合)` |
| `111003` | 山猿 | 1 | `remotePetsFight_1110030.skel` | 4 | `DirectDamage(3700主攻)` + 敌方 `ApplyControl(Stunned, 1次出手)` |
| `112002` | 封豨 | 2 | `remotePetsFight_1120020.skel` | 4 | `DirectDamage(9000主攻)` + 敌方 `ApplyStatBuff(Attack -2000bps, 1回合)` |
| `112005` | 蜂翁 | 2 | `remotePetsFight_1120050.skel` | 1 | `DirectDamage(3000主攻)` (高频 1 回合出手验证) |
| `113001` | 白泽 | 3 | `remotePetsFight_1130010.skel` | 3 | `DirectDamage(9000主攻)` + 主角 `ApplyStatBuff(Crit +2000bps, 1回合)` |
| `113006` | 狌狌 | 3 | `remotePetsFight_1130060.skel` | 3 | `Heal(7500主攻)` + 主角 `ApplyStatBuff(Speed/Defense +1000bps, 1回合)` |
| `114001` | 应龙 | 4 | `remotePetsFight_1140010.skel` | 5 | `DirectDamage(35000主攻)` (高爆发长间隔验证) |
| `114004` | 九尾狐 | 4 | `remotePetsFight_1140040.skel` | 2 | `DirectDamage(10000主攻)` + 敌方 `ApplyStatBuff(Defense -4000bps, 1回合)` |
| `115001` | 青龙 | 5 | `remotePetsFight_1150010.skel` | 1 | `DirectDamage(6000主攻)` + 主角 `ApplyStatBuff(Crit +1000bps, 常驻, 上限5层)` |
| `115003` | 朱雀 | 5 | `remotePetsFight_1150030.skel` | 2 | `DirectDamage(12000主攻; 若目标已眩晕升级18000)` + 条件延长眩晕 1 层 |

(可按需追加 `115004 玄武` 叠层治疗与 `115002 白虎` 连反叠层, 均已有独立 `.skel`.)

### 7.2 精选 15 只怪物 (`monsters_spine/`, 10 普通怪 + 5 Boss)

- **普通怪 (10 只, 默认 `DefaultPetID = 0` 覆盖 2v1; 可在布阵页选配敌宠变 2v2)**:
  - `100001 黑翅狂鸟` (`1000090.skel`), `100002 猪哥` (`1000020.skel`), `100003 符灵笤帚` (`1000030.skel`), `100004 菜市妖猫` (`1000040.skel`), `100005 天蝎座` (`1000050.skel`), `100006 血蜈蚣` (`1000060.skel`), `100007 黄耳` (`1000070.skel`), `100008 沙罗慢蛇` (`1000080.skel`), `100010 往生无路` (`1000100.skel`), `100009 黑翅狂鸟精英` (`1000090.skel`, 配 `DefaultPetID = 112005` 供 2v2 验证).
- **Boss (5 只, 自带大招/被动与默认伴生灵宠, 默认覆盖 2v2 实战)**:
  - `101001 镇双山` (`1010010.skel`, 伴生 `113001 白泽`), `101002 千针坊主` (`1010020.skel`, 伴生 `111003 山猿`), `101003 丝夫人` (`1010030.skel`, 伴生 `114004 九尾狐`), `101004 沙坡狼王` (`1010040.skel`, 伴生 `112002 封豨`), `101005 镇岳罗刹` (`1010050.skel`, 伴生 `115001 青龙`).

### 7.3 精选核心战斗 Spine 特效 (`battle_effect/`, 非 low 档)

| EffectID | EffectKey | 源文件 | AttachType | 用途 |
| --- | --- | --- | --- | --- |
| `101` | `fx_fireball` | `bodyTrial_fireball_skeleton.skel` | `Projectile` | 远程普攻/灵宠火系弹道 |
| `102` | `fx_ghost_bullet` | `bodyTrial_ghostBullet_skeleton.skel` | `Projectile` | 远程法术/幽冥弹道 |
| `201` | `fx_fire_hit` | `bodyTrial_fireBeAtk_skeleton.skel` | `Target` | 普攻/火系受击爆发 |
| `202` | `fx_black_hit` | `bodyTrial_blackPower_skeleton.skel` | `Target` | 暴击/大招重击受击 |
| `301` | `fx_magic_shield` | `bodyTrial_magicShield_skeleton.skel` | `BuffLoop` | 护盾常驻表现 |
| `302` | `fx_red_shield` | `bodyTrial_redShield_skeleton.skel` | `BuffLoop` | 反击/增伤护体 |
| `303` | `fx_ghost_buff` | `bodyTrial_ghostBuff_skeleton.skel` | `BuffLoop` | 减益/DoT 状态环 |
| `304` | `fx_blue_array` | `bodyTrial_blueFaZhen_skeleton.skel` | `Caster` | 治疗/增益法阵 |
| `305` | `fx_red_array` | `bodyTrial_redFaZhen_skeleton.skel` | `Caster` | 大招/狂暴起手阵 |
| `306` | `fx_absorb_line` | `bodyTrial_absorbLine_skeleton.skel` | `Projectile` | 吸血/偷攻连线 |

---

## 8. HUD 与 Lua 层精简对齐

1. **`Lua/common/data.lua`**:
   - 改为读取 `/Game/Data/DT_Monster`, `/Game/Data/DT_Pet`, `/Game/Data/DT_Skill` 三张正交表.
   - `M.State` 新增 `SelectedEnemyPetID` (支持 `0` = 2v1 单怪 / 非 `0` = 2v2 敌方带宠, 或使用怪物默认伴生宠).
   - 保持 `PageHome / PageCodex / PageLoadout / PageBattlePrep` 头像与属性展示正常可用.
2. **`Lua/UserWidget/Battle/WBP_BattleHUD.lua`**:
   - **删除**: `PlaybackEvents`, `PlaybackIndex`, `StepTimer`, `StageHero/StageAllyPet/StageFoe` 假序列帧刷帧与 `LungeTimer`.
   - **保留与增强 (纯 UI 覆盖层)**:
     - 订阅 `BattleFlowComponent` 的实时动态委托: `OnBattleStartedDynamic`, `OnBattleRoundChangedDynamic`, `OnBattleActionStartedDynamic`, `OnBattleFeedbackDynamic` (飘字/暴击/闪避/连击/反击/眩晕/吸血/护盾实时刷新), `OnBattleBuffChangedDynamic`, `OnBattleResultReturnedDynamic`.
     - 展示双方主角 HP + 护盾条 + 能量条 (`0..10000`) + Buff 图标/剩余回合 + 双方伴生灵宠头像与出手倒计时提示 + 速度行动条 + 倍速 (`1x/2x/4x`) 与暂停按钮.
     - 倍速按钮统一调用 `ScenarioBattle::SetBattlePlaybackRate(Rate)` (同时同步所有参战 Spine 单位与特效播放速率, 避免盲目篡改全局世界时间膨胀干扰 UI 动画).

---

## 9. 权限门清单 (`prototype_permissions.yaml`)

> 执行代理 (CodeBuddy) 动手写任何源码前, 必须先由用户确认完成下述 `NO -> YES` 临时切换及新增节点登记, 并重新读取 `Docs/Architecture/prototype_permissions.yaml` 确认生效; 任务结束后必须询问用户是否将 2 个原 `NO` 节点恢复为 `NO`.

### 9.1 保持 `NO` 绝对不动的核心节点 (零侵入证明)

- `cls_FBattleActionQueueEntry` (`NO`)
- `cls_FBattleUnitGroup` (`NO`)
- `cls_UCleanSoftTissueSpineRegistryAsset` (`NO`)
- `cls_FUnitSpineAssetEntry` (`NO`)
- `enum_ECleanSoftTissueUnitFacing` (`NO`)
- `Base/Core/CleanSoftTissueGameMode`, `CleanSoftTissuePlayerController` (`NO`)
- 全部 `Base/Support/*` (`NO`)
- 全部 `Game/Plugins/*` (绝对禁止修改)

### 9.2 需要临时切换为 `YES` 的现有 `NO` 节点 (仅 2 个)

| 节点键 | 目标文件 (相对 `Game/Source/CleanSoftTissue/`) | 精确改动范围 |
| --- | --- | --- |
| `cls_UCleanSoftTissueBattleFlowComponent` | `Public/Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h`<br>`Private/Gameplay/Battle/CleanSoftTissueBattleFlowComponent.cpp` | 1. 接入 2v1/2v2 伴生灵宠生成与初始化.<br>2. 新增 `OnRoundStarted` 跨回合 Buff/DoT/灵宠间隔调度.<br>3. 删除旧 `PlaybackEvents` 缓存, 新增实时战斗反馈动态委托与血量/护盾/能量快照.<br>4. 终局保留单位至 `OnExit`/下次开战再 `ClearPreviousBattle`. |
| `cls_ACleanSoftTissueScenarioBattle` | `Public/Gameplay/Battle/CleanSoftTissueScenarioBattle.h`<br>`Private/Gameplay/Battle/CleanSoftTissueScenarioBattle.cpp` | 1. 配置 2D 舞台 4 站位坐标并应用到生成单位.<br>2. 挂载/管理轻量 Spine 特效播放入口与倍速/暂停接口.<br>3. 清理 17 参数 `SetupBattleTeams` 与 `GetBattlePlaybackEvents`, 改用结构化 `FStartBattleData` 与表 ID 装配辅助方法. |

### 9.3 需要在 `prototype_permissions.yaml` 新登记的节点 (全部设为 `YES`, 严格控制在最小集合)

| 拟登记节点键 | 归属目录 | 职责 |
| --- | --- | --- |
| `cls_FPetConfigRow` | `Public/Gameplay/CleanSoftTissueConfigRows.h` | `DT_Pet` 行结构 |
| `cls_FBattleEffectConfigRow` | `Public/Gameplay/CleanSoftTissueConfigRows.h` | `DT_BattleEffect` 行结构 |
| `cls_FBattleAtomicEffectSpec` | `Public/Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillTypes.h` | 原子效果规格与 Buff 实例结构 |
| `cls_FBattleBuffInstance` | `Public/Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillTypes.h` | 回合/行动 Buff 运行时实例 |
| `cls_FBattleFeedbackEvent` | `Public/Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h` | 实时战斗反馈事件载荷 (供 HUD 飘字/状态同步) |
| `cls_UCleanSoftTissueBattleHealShieldGE` | `Public/Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleHealShieldGE.h` | 通用 Instant 治疗/护盾/能量 GE |
| `cls_UCleanSoftTissueBattleBuffStatGE` | `Public/Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleBuffStatGE.h` | 通用 Infinite 属性增减益与状态 Tag GE |
| `cls_UCleanSoftTissueBattleSkillExecutor` | `Public/Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillExecutor.h` | 统一六维判定链 + 8 类原子效果执行与触发器派发 |
| `cls_UCleanSoftTissueBattleActiveSkillGA` | `Public/Gameplay/Battle/Abilities/CleanSoftTissueBattleActiveSkillGA.h` | 主角/怪物满能量大招通用 GA |
| `cls_UCleanSoftTissueBattlePetActionGA` | `Public/Gameplay/Battle/Abilities/CleanSoftTissueBattlePetActionGA.h` | 伴生灵宠主动技通用 GA |
| `cls_ACleanSoftTissueBattleEffectActor` | `Public/Gameplay/Battle/Framework/Visual/CleanSoftTissueBattleEffectActor.h` | 轻量 Spine 特效承载 Actor (内部复用 `UCleanSoftTissueUnitVisualComponent`, 零 Spine 头文件扩散) |

### 9.4 已有 `YES` 权限直接可改的节点

- `cls_UCleanSoftTissueUnitVisualComponent`, `cls_ACleanSoftTissueUnit` (增加 `OnAnimationEvent`, 语义槽位播放, 倍速控制)
- `cls_UCleanSoftTissueBattleAttributeSet`, `cls_UCleanSoftTissueBattleDamageExec`, `cls_UCleanSoftTissueBattleDamageGE`, `cls_UCleanSoftTissueBattleGA`, `ns_CleanSoftTissueBattleGameplayTags`
- `cls_FBattleAttributeValues`, `cls_FBattleTeamData`, `cls_FStartBattleData`, `cls_UCleanSoftTissueBattleComponent`
- `cls_UCleanSoftTissueBattleAttackGA`, `cls_UCleanSoftTissueBattleDeathGA`
- `cls_FMonsterConfigRow`, `cls_FSkillConfigRow`
- `cls_UCleanSoftTissueAssetSetupCommandlet`, `file_Private_Z_Tests_CleanSoftTissueBattleFlowTests_cpp`, `file_Private_Z_Tests_CleanSoftTissueBattleActionQueueTests_cpp`
- `Lua/common/data.lua`, `Lua/UserWidget/Battle/WBP_BattleHUD.lua`, `Lua/UserWidget/Main/PageBattlePrep.lua`, `PageCodex.lua`, `PageLoadout.lua`, `PageHome.lua`

---

## 10. 面向 CodeBuddy 的分期实施计划与验收标准

建议按以下 4 个独立 Phase 顺序派单给 CodeBuddy (每个 Phase 结束均单独跑编译与验收, 确保可回滚, 零堆积):

### Phase 1: 属性集, 3 个通用 GE, Buff/DoT 容器与原子效果内核

- **目标**: 打通四表 C++ 结构体, 完整 25 项战斗属性, 乘法防御+六维六抗判定链, `ActiveBuffs` 回合/行动寿命管理与 DoT 结算, 以及 8 类原子效果执行器.
- **主要改动**:
  - 扩展 `CleanSoftTissueBattleTypes.h`, `CleanSoftTissueBattleAttributeSet`, `CleanSoftTissueBattleDamageExec`, `CleanSoftTissueBattleGameplayTags`, `DefaultGameplayTags.ini`.
  - 新增 `BattleHealShieldGE`, `BattleBuffStatGE`, `BattleSkillTypes`, `BattleSkillExecutor`.
  - 扩展 `UCleanSoftTissueBattleComponent` 支持 Buff 生命周期 (`ApplyBuff`, `TickBuffs`, `RemoveBuff`, `HasStateTag`), 护盾/能量/治疗读写, 及触发器安装与派发.
  - 重构 `CleanSoftTissueConfigRows.h` 落地四表结构 (`FMonsterConfigRow`, `FPetConfigRow`, `FSkillConfigRow`, `FBattleEffectConfigRow`).
- **验收标准**:
  - `Tools\build.bat` (`CleanSoftTissueEditor Win64 DebugGame`) 0 errors.
  - 新增单元测试覆盖: 暴击跳过闪避, 连击衰减与 5 击上限, 护盾先吸后扣血, 吸血回血, 能量充能与反击豁免, DoT 按回合扣血与到期卸载, 眩晕跳过出手并清控.

### Phase 2: 实时步进流程, 2v1 / 2v2 宠物出手与 Spine `show` 事件同步

- **目标**: 打通真实 Spine 动画 `show` 事件帧同步结算, 2v1/2v2 伴生灵宠生成与按间隔回合出手, 主角满能量自动放大招, 反击立即插队, 以及砍掉 `PlaybackEvents` 冗余.
- **主要改动**:
  - `UCleanSoftTissueUnitVisualComponent`: 新增 `OnAnimationEvent`, `PlaySemanticAnimation`, `SetPlaybackRate`.
  - 重构 `BattleAttackGA` (接 `show` 事件帧 + 连击递归 + 反击判定 + `OnAnimationFinished` 收口), 新增 `BattleActiveSkillGA`, `BattlePetActionGA`, 调整 `BattleDeathGA`.
  - 新增 `ACleanSoftTissueBattleEffectActor` (复用 `UCleanSoftTissueUnitVisualComponent` 播挂点/弹道/常驻特效).
  - 更新 `UCleanSoftTissueBattleFlowComponent` 与 `ACleanSoftTissueScenarioBattle`: 4 站位摆位, 2v1/2v2 宠物初始化, 跨回合 `HandleRoundStarted` (Buff/DoT + 宠物间隔入队), 实时事件广播, 终局定格.
- **验收标准**:
  - `Tools\build.bat` 0 errors.
  - `Tools\run_tests.bat` 全通过, 新增 2v1 (主角+蜂翁 vs 怪物), 2v2 (主角+山猿眩晕 vs Boss+朱雀), 满能大招, 反击插队自动化测试.
  - `python Docs/Architecture/architecture_board.py` 刷新看板: `Base -> Gameplay` 越层依赖 = `0`, 零新增循环依赖.

### Phase 3: 桌面资源包自动化管线与首批精选样板灌库

- **目标**: 交付可重复执行的 Spine 3.8 -> 4.3 + XOR `0x1040` 解码 + 四表 CSV 导出 + UE Commandlet 灌库流水线, 导入第 7 节的 10 灵宠 + 15 怪物 + 10 核心特效.
- **主要改动**:
  - 新增 `Game/Scripts/import_xddq_battle_pack.py` (`--pack-dir <path> --mode starter|all`).
  - 扩展 `UCleanSoftTissueAssetSetupCommandlet` 支持 `-ImportBattlePack` 批量导入 Spine 4.3, 注册 `DA_BattleSpineRegistry`, 构建四张 DataTable.
- **验收标准**:
  - 跑通脚本与 `-run=CleanSoftTissueAssetSetup -ImportBattlePack`, 0 error.
  - 核实 `DT_Monster` (>= 15 行), `DT_Pet` (>= 10 行), `DT_Skill` (覆盖 10 只灵宠技能 + 普攻 + 示例大招/被动), `DT_BattleEffect` (10 行), 且 `DA_BattleSpineRegistry` 内全部 `SpineTag` 均可成功加载骨骼与动画.

### Phase 4: 真实 Spine2D 舞台与 Lua HUD / 布阵页全面切换

- **目标**: 退役 `WBP_BattleHUD.lua` 旧 PNG 序列帧舞台, 接入实时战斗事件流, 布阵页支持 2v1 / 2v2 选择, 整套实战闭环可玩.
- **主要改动**:
  - 更新 `Lua/common/data.lua` 读取四张正交表并拼装新 `FStartBattleData`.
  - 更新 `Lua/UserWidget/Battle/WBP_BattleHUD.lua` 监听实时战斗委托驱动血条, 护盾条, 能量条, Buff 图标, 飘字, 行动条与倍速/暂停.
  - 同步适配 `PageBattlePrep.lua`, `PageCodex.lua`, `PageHome.lua`, `PageLoadout.lua` 兼容新四表结构 (布阵页支持切换 2v1 / 2v2).
- **验收标准**:
  - PIE 实机进入战斗分别验证 2v1 与 2v2: 场上真实 Spine 单位站位/朝向正确, `show` 帧精准同步受击动作/弹道特效/飘字/血盾能变化, 灵宠按间隔回合独立出手, 死亡定格后弹出结算, 1x/2x/4x 倍速与暂停均无穿帮.
  - 跑通 `Tools\check_machine.ps1` 全 PASS.
  - 刷新 `ArchitectureBoard.html`, 输出 `git status --short` 权限合规清单, 并询问用户回收 2 个临时解锁的 `NO` 节点权限.

---

## 11. 收工通用检查清单 (每次 CodeBuddy 派单必检)

1. 标点仅 ASCII, 注释只用 `//` 且后不接空格, `#include` 全相对 `Public/` 根路径.
2. 日志仅走 `print` / `print_dev`, 正文全 ASCII 英文且以 `类名::函数名` 开头.
3. 严禁硬编码盘符路径, 严禁修改 `Game/Plugins/` 下任何文件.
4. 编译只允许 `CleanSoftTissueEditor Win64 DebugGame` (`Tools\build.bat`).
5. 收工前执行 `python Docs/Architecture/architecture_board.py`, `Tools\check_machine.ps1` 与 `git status --short` 权限映射核对.
