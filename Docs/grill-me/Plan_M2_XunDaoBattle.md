# 《寻道挂机》M2 战斗里程碑执行规格

> 记录时间：2026-12-11。
> 读者：人（项目负责人）与 AI。
> 状态：待批准。

## 1. 目标

在编辑器 Play 模式下，从第 1 层起跑通「5v5 实时战斗能赢、打不过会弹战报并在 2.5 秒后自动重开」这一条闭环，覆盖 mvp 第 6 节第 1~7 项验收。

一句话：**M1 的战斗核已经能跑，M2 是把它的 5 个真 bug 修掉，再把 3 张缺资产的数据表补上。**

## 2. 已确认的前提（实测，非推测）

| 项 | 结论 | 证据 |
|---|---|---|
| 编译 | 通过 | UBT 日志 `Result: Succeeded`（2026-12-10 23:12:29） |
| 速度回合队列 | 已实现 | `CleanSoftTissueBattleFlowComponent.cpp:571-579`（`10000/Speed` 入队）、`:636-671`（路程推进与回合判定）、`:43-63`（同速排序） |
| 超时裁定 | 已实现，判敌方胜 | `:649-654`（`Timeout → EBattleTeam::Enemy`），上限钳 1..30（`:522`、`:949`） |
| 能量与满能放招 | 已实现 | `CleanSoftTissueBattleHelper.cpp:1145-1183`（命中／受击充能含 `EnergyRegen`）、`CleanSoftTissueBattleActiveSkillGA.cpp:107-172`（满能插队并清零） |
| 5 类招式机制 | 已实现 | 群攻读 `SkillRow->TargetCount`（`CleanSoftTissueBattleHelper.cpp:952-960`）、召唤读 `SummonConfigID/SummonInsertPosition`（`:980-983`）、DoT／护盾／眩晕走原子效果 `ApplyDot/AddShield/ApplyControl` |
| 3 类秘法机制 | 已实现 | 开场／血线／事件分别挂 `OnBattleStarted`、`OnHPAttribute`、`GameplayEvent`（`CleanSoftTissueBattlePassiveGA.cpp:37-90`）；**血线已有边沿防抖**（`:187-197` 的 `bHpThresholdArmed`） |
| `Damage.Indirect` 防循环 | 已实现 | `bIndirectDamage` → 打标（`CleanSoftTissueBattleHelper.cpp:1011`）→ 跳过受击事件（`:477`） |

**结论：机制真源确定为 `AtomicEffects` 原子效果数组。** 新加的 `XunDaoCategory`、`XunDaoTrigger/Event/Effect`、`BaseValue`、`bTriggerOncePerBattle` 共 6 个字段当前无读取点，属于展示性或冗余字段，**M2 不补 CSV 列、不改结构体**，留待真正需要「招式五分类」界面标签时再启用。

## 3. M2 施工清单

### S1｜战斗核 5 个真 bug（纯代码，无决策依赖，先做）

| # | 缺陷 | 位置 | 修法 | 后果 |
|---|---|---|---|---|
| 1 | 前补打乱槽位顺序 | `CleanSoftTissueBattleFlowComponent.cpp:982` | `RemoveAllSwap` 改保序移除 | 违反 mvp §2.2「存活单位始终连续占据 0..AliveCount-1」，前排对撞会打到错的人 |
| 2 | 斩首判定不看死者阵营 | 同文件 `:1188-1193` | 判定用死者所在阵营推导胜方 | 敌方 Boss 先死会误判我方负 |
| 3 | 战报状态跨场累加 | 同文件 `ClearPreviousBattle` | 复位 `AllyDamageByName`／`HeroDamageTaken`／`RecordedKillerName`／`RecordedLethalSkillName` | 第 2 场的伤害占比是第 1、2 场之和 |
| 4 | 阵亡单位不出行动队列 | 同文件 `:636-644` | 推进前剔除已阵亡单位的队列条目 | 尸体继续占路程，实际出手次数被吃掉 |
| 5 | 召唤标签池仅 4 个且不复用 | 同文件 `:1102-1114` | 单位销毁时从 `BattleUnits` 摘除，允许标签回收 | 单场最多只能召唤 4 次，与「死一个还能再召」不符 |

验收：S1 完成后进 Play，第 1 层能赢；连续两场后战报数字不叠加；友方单位阵亡后其余单位前移一格且顺序正确。

### S2｜补齐 3 张缺资产的数据表

| 表 | 现状 | 动作 |
|---|---|---|
| `DT_Floor` | 仅 `Game/Config/Csv/DT_Floor_Import.csv`（10 层，第 5／10 层为 Boss） | 跑命令生成 uasset |
| `DT_Equipment` | 仅 CSV（12 部位） | 同上 |
| `DT_GachaPool` | 仅 CSV（4 池） | 同上 |

命令已存在且已支持这三张表：`UCleanSoftTissueAssetSetupCommandlet::Main` 的 `-ImportXunDaoTables` 分支（`CleanSoftTissueAssetSetupCommandlet.cpp:821-854`）。

验收：`Game/Content/Data/` 下出现 `DT_Floor`／`DT_Equipment`／`DT_GachaPool` 三个 uasset，行数分别为 10／12／4，且 `UXunDaoGameDataSubsystem` 能查到。

### S3｜战报口径补齐（mvp §2.3 的三项）

| 项 | 缺口 | 动作 |
|---|---|---|
| 各友方伤害占比 | DoT 与固定伤害不进 `RecordDamage`，占比偏低 | 在 DoT 周期结算与固伤落地处补记 |
| 主角总承伤 | 已记，含间接伤害与否需确认 | 确认口径：间接伤害计入承伤但不触发受击事件 |
| 死因（单位名＋技能名） | 间接伤害不走 `RecordLethalBlow` | 补间接伤害的致命一击记录 |

验收：主角被 DoT 打死时，战报仍能正确显示「谁、用什么技能」杀死，且伤害占比合计为 1。

### S4｜失败重开与查怪

| 项 | 现状 | 动作 |
|---|---|---|
| 2.5 秒自动重开 | 已实现（`XunDaoScenario.cpp:389-393`，`AutoRetrySeconds = 2.5`） | 无需改动，仅验收 |
| 主角死弹战报 | 已广播 `OnDefeatReportReady` | 无需改动，仅验收 |
| 点怪看实时 buff | 未实现 | M2 只保证 `UCleanSoftTissueBattleComponent` 能按需吐出当前 Tag 计数，UI 留 M4 |

验收：故意让主角死，2.5 秒后自动重开同一层，最高通关层不降。

## 3.5 已拍板的决策

| 决策 | 结论 | 影响 |
|---|---|---|
| 5 类招式／3 类秘法的机制真源 | `AtomicEffects` 原子效果数组；`XunDaoCategory` 等 6 个字段继续闲置 | S2 不改 CSV 列、不改结构体 |
| 稀有度档位 | **保持 4 档**（凡品／灵品／玄品／道品），不对齐原作 10 档 | `DT_Floor.RarityWeights` 继续写 4 个值，S2 不重写 CSV |
| 回合上限与超时裁定 | 沿用现有 30 回合、超时判敌方胜；不引入天劫、不加平局 | S1 不触碰 `:649-654` 的裁定逻辑 |

### 参考资料的处理结论

`《寻道大千》四系统深度解析` 与其配置表底稿（12 张工作表）已核对，**对 M2 零影响**：其中不含任何战斗公式、出手顺序或伤害结算。

留给 M3 的两条有效输入：

1. 装备词条的 14 个属性列（攻击／生命／防御／速度＋六维＋六抗）与 `FBattleAttributeValues` 字段一一对应，而 `EXunDaoStat` 只暴露了 10 种且缺击晕／连击／闪避／反击。M3 扩枚举即可，不动战斗。
2. 底稿中的 `效果属性`／`主动技能`／`被动技能` 全是裸 ID（如 `362001`、`570105`），原作效果定义在未导出的表里。**只能借用名称与数值区间，机制必须按 `mvp.md` 自行实现。**

## 4. 权限门清单

`prototype_permissions.yaml` 当前 96 个节点中无 `NO` 条目，本次 M2 触达文件全部为 `YES` 或未收录（默认 `YES`）。

| 文件 | 节点 | 权限 |
|---|---|---|
| `Public/Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h` | `cls_UCleanSoftTissueBattleFlowComponent` | YES |
| `Private/Gameplay/Battle/CleanSoftTissueBattleFlowComponent.cpp` | 同上 | YES |
| `Private/Gameplay/Battle/Framework/Common/CleanSoftTissueBattleHelper.cpp` | `cls_FFBattleAtomicEffectSpec` 所属模块 | YES |
| `Private/Gameplay/Battle/Abilities/CleanSoftTissueBattlePassiveGA.cpp` | `cls_UCleanSoftTissueBattlePassiveGA` | YES |
| `Private/Gameplay/XunDao/XunDaoScenario.cpp` | 未收录（新增） | YES（默认） |
| `Config/Csv/*.csv`、`Config/DefaultGameplayTags.ini` | 未收录 | YES（默认） |

**已知失效节点（只报不改，等你自己改 yaml）**：6 个指向已删 Lua 的节点——`PageBattlePrep`、`PageCodex`、`PageHome`、`PageLoadout`、`skills/dispatcher`、`skills/hero/zhanxian/ult`；外加 `cls_CleanSoftTissueModule` 与实际类名 `FCleanSoftTissueModule` 对不上。

## 5. 验收标准

S1~S4 全部完成后，在编辑器 Play 模式下逐条过：

1. 进 Play 直接是第 1 层战斗，双方 5 槽位内单位按间距站好，Spine 待机动画在播。
2. 速度快的先出手，回合数递增；撑到第 30 回合仍未分胜负时判我方失败并弹战报。
3. 前排单位阵亡后，后排自动前移一格补位，后续攻击命中新的前排。
4. 触发召唤时按配置插到最前／中间／最后，友方满 5 单位后不再生成。
5. 主角普攻命中涨能量、受击也涨能量，满 100% 自动放招式并立刻清零。
6. 单体／群攻／DoT／治疗护盾／眩晕 5 类招式各跑一次，效果可肉眼分辨。
7. 开场加盾、血线增伤（受击多次只触发一次）、受击反伤（双方都有反伤时不报错不卡死）三种秘法各跑一次。
8. 主角死亡后 2.5 秒自动重开当前层；灵宠死亡不判负。

## 6. 明确不做

- 不做 5 类招式的界面分类标签（`XunDaoCategory` 继续闲置）。
- 不做查怪浮窗、不做 HUD、不做配装／抽卡面板（全部归 M3／M4）。
- 不动 `prototype_permissions.yaml`。
- 不改 `WBP_BattleHUD.lua`（972 行仍绑已删的 `BattlePlaybackComponent`，M4 整体替换时一并处理）。
- 不引入天劫、不把回合上限改成 20、不加平局枚举（沿用现有 30 回合与超时判敌方胜）。
- 不把稀有度扩到 10 档、不搬《寻道大千》的精怪／神通／内丹／化形／打造任意一套系统。
- 不做数值平衡。

## 7. 遗留清理（M2 内部顺带，不算独立阶段）

| 项 | 位置 | 处理 |
|---|---|---|
| 旧表 CSV 与源码引用 | `Config/Csv/DT_Pill_Import.csv`、`DT_DaoBody_Import.csv`、`DT_ShopRule_Import.csv`、`DT_SoloStage_Import.csv` | M2 不动；`-ImportBattlePack` 分支仍在重建 `DT_Pill`／`DT_DaoBody`（`CleanSoftTissueAssetSetupCommandlet.cpp:760-769`），等 M3 做减法时一并摘除 |
| 尸体 Lua 控制器 | `WBP_BattleHUD.lua` 972 行 | M4 随 UI 替换一并删除 |
| 失效权限节点 | 6 个已删 Lua 节点 + `cls_CleanSoftTissueModule` 命名不符 | 只报不改，等用户自己改 yaml |
