# 《寻道挂机》M3~M5 执行规格

> 记录时间：2026-12-11。
> 读者：人（项目负责人）与 AI。
> 状态：待批准。
> 前置：M1／M2 已按 `Plan_M2_XunDaoBattle.md` 交付完毕。

## 0. 里程碑编号对齐

| 里程碑 | 内容 | 实测现状 |
|---|---|---|
| M1 地基 | 战斗核复活、8 张表、4 个子系统、`Scenario.XunDao` 首发 | 代码完成；**8 张表只导了 5 张，且 5 张全部落后于 CSV** |
| M2 战斗 | 5v5 队列、速度回合、能量与 5 类招式、3 类秘法、战报三项 | 代码完成；5 个会判错的缺陷待修 |
| **M3 经济·抽卡·配装** | 灵光双来源、首通、离线邮件、4 池软保底、12 部位装备、支配不等式、下一场生效快照 | **代码已完成约 95%**，缺 2 处接缝与 1 次数据导入 |
| **M4 六面板** | HUD／查怪／战报／配装／抽卡／离线邮件，无头烤制 + Lua 绑定 | **挂起**：视觉方向未定，负责人指示跳过 |
| **M5 验收与交付** | 12 项实机用例、Win64 打包、同屏 Spine 性能实测 | **0%** |

## 1. M3：不重建，只收尾

### 1.1 已实现清单（逐项核实，非推测）

| 能力 | 实现位置 | 状态 |
|---|---|---|
| 在线灵光按最高层产出 | `XunDaoEconomySubsystem.cpp:130-145`，0.5 秒 Ticker，不足 1 点时累积不丢 | 正确 |
| 首通一次性灵光 | `:100-125`，只在新纪录层发放 | 正确 |
| 初始化即生成 100 抽离线邮件 | `:27` → `GenerateDebugOfflineMail(3600.0, 100)` | 正确 |
| 邮件逐条领取 | `:150-163`，已领取不可重复 | 正确 |
| 4 池按层解锁 | `XunDaoGachaSubsystem.cpp:77-99` | 正确 |
| 软保底 50 抽递增 | `:116-171` | 正确 |
| 单抽/十连同价同队列 | `:431-503` | 正确 |
| 逐件翻牌状态机 | `:504-566`（`PresentNextResult` / `ResolveEquipDecision`） | 正确 |
| 12 部位装备存储 | `XunDaoLoadoutSubsystem.cpp:45-100` | 正确 |
| 严格支配不等式 | `:63-89`：稀有度与所选属性全 `>=`，且至少一项 `>` | 正确 |
| 空位直穿／关自动弹二选一／开自动自动结算 | `:102-137` | 正确 |
| 招式与秘法解锁升星、满星转灵光 | `:266-344` | 正确 |
| 灵宠解锁与前后站位 | `:238-265`、`:345-369` | 正确 |
| 下一场生效快照 | `:370-393` | 正确 |

### 1.2 M3 只剩三件事

| # | 事项 | 位置 | 为什么必须做 |
|---|---|---|---|
| M3-1 | **数据导入**：把 8 张表从 CSV 刷成资产 | `-ImportXunDaoTables` | `DT_Floor`／`DT_Equipment`／`DT_GachaPool` 根本没资产；另 5 张资产停留在 12-03，但 CSV 已到 12-08。**不导就没有楼层、没有装备、没有卡池** |
| M3-2 | **星级接进战斗** | `XunDaoLoadoutSubsystem.cpp:391` 算出 `StarDamageScale`，但全工程**无消费点** | mvp 验收项 11 要求「重复升星提倍率」。现在升星只改快照里的一个数字，进战斗就被丢掉 |
| M3-3 | **装备属性池扩到六维四抗** | `XunDaoTypes.h:20-32` 的 `EXunDaoStat` | 现只有 10 种且缺击晕／连击／闪避／反击；而 `FBattleAttributeValues` 早已有这 10 项字段。扩枚举即可，不动战斗 |

**M3-2 的具体修法**：在 `AXunDaoScenario::BuildAllyFormation` 组装主角技能时，把 `Snapshot.StarDamageScale` 通过 `SetByCaller` 的 `Data.DamageMultiplier` 传进该招式；或在 `BattleHelper` 结算时按施法者的星级系数缩放倍率。二者选其一，**必须在快照冻结之后读取**，保证本场不随 UI 变化。

**M3-3 的可选性**：不做也能跑通验收；做了会让「换装变强」的手感明显。建议放在 M3 末尾，作为 M5 实机前的体验补强。

### 1.3 M3 验收标准

1. 进 Play 后控制台出现 `UXunDaoGameDataSubsystem::Initialize character=16 trick=32 occultism=60 pet=? floor=10 equipment=12 pool=4`，七个数字全非 0。
2. 初始就有 1 封邮件，领取后灵光正好增加 `100 × PullCost`。
3. 卡在第 3 层反复失败时，灵光仍按最高通关层持续增长。
4. 打通第 3 层后：当前层变 4、最高层变 3、拿到该层首通灵光。
5. 单抽与十连扣费一致，结果逐件翻开。
6. 关自动装配时抽到已有部位会弹二选一；开自动装配时按不等式判定，且**平级装备不会被替换**。
7. 升星后本场伤害不变，下一场伤害提高。

## 2. M4：六面板

### 2.1 面板清单与数据来源

| # | 面板 | 数据来源（只读查询或委托） | 关键交互 |
|---|---|---|---|
| 1 | `WBP_MainHUD` | `UXunDaoEconomySubsystem`（层数/最高层/灵光/每秒）、`AXunDaoScenario`（战斗阶段/当前快照） | 常驻；侧边四个入口按钮 |
| 2 | `WBP_MonsterDetailPopup` | `UCleanSoftTissueBattleComponent` 的 Tag 计数与属性 | 战斗中点击敌方单位弹出 |
| 3 | `WBP_BattleReportPopup` | `AXunDaoScenario::OnDefeatReportReady` | 展示伤害占比/主角承伤/死因，2.5 秒倒计时，可手动关闭 |
| 4 | `WBP_LoadoutPanel` | `UXunDaoLoadoutSubsystem` 全量查询 | 12 部位、1 招式、3 秘法、0/1 灵宠与前后站位；标注「下一场生效」 |
| 5 | `WBP_OfflineMailPanel` | `UXunDaoEconomySubsystem::GetOfflineMails` | 逐条领取，不做一键领取 |
| 6 | `WBP_GachaPanel` | `UXunDaoGachaSubsystem` 全部委托 | 4 池、单抽/十连、自动装配开关与属性多选、逐件翻牌、二选一弹窗 |

### 2.2 技术路线（沿用已定红线）

- **蓝图零逻辑**：控件树由 commandlet 生成，蓝图只保留布局与绑定。
- **无头烤制**：扩展现有 `UCleanSoftTissueBakeUICommandlet`，把 6 个 `WBP_*` 的控件树一次生成，不需要手搭。
- **Lua 绑定**：每个面板一个 `Lua/UserWidget/XunDao/WBP_*.lua`，只做「读委托 → 刷控件」与「按钮 → 调子系统接口」，不写数值。
- **UIList 扩表**：`RebuildUIListDataTable`（`CleanSoftTissueAssetSetupCommandlet.cpp:363-396`）目前只注册 `MainShell`／`hud`／`GM` 三行，需扩到 9 行。

### 2.3 M4 开工前必须先定的一件事

`Docs/UI_Wireframe_XunDao/` 有 22 套骨架与风格，`Docs/UI_Design_V4_Wenren/` 另有一版文人水墨方向。**两套并存，没有定稿**。M4 的第 1 步就是从中定 1 套，否则控件树的尺寸与层级会反复重烤。

建议：以 V4 文人水墨为视觉基调，取 `Docs/UI_Wireframe_XunDao/` 里 S03（右侧抽屉）或 S11（沉浸 HUD）的骨架——因为「战斗中随时改配装且不暂停」最适合抽屉或浮层，而不是整页替换。

### 2.4 M4 施工顺序

```
M4-1 定风格 + 出 6 面板的控件命名与层级清单（纯文档，可评审）
M4-2 扩 BakeUICommandlet，一次烤出 6 个 WBP 的空壳控件树
M4-3 写 6 个 Lua 控制器，逐个接委托
M4-4 扩 UIList 到 9 行，接进 MainShell 导航
M4-5 删除尸体的 WBP_BattleHUD.lua（972 行绑已删的回放组件）
```

### 2.5 M4 验收标准

1. 进 Play 直接看到 HUD：当前层、最高层、灵光、每秒产出、主角能量条、战场。
2. 点敌方单位弹出详情，能看到名称、描述、技能，以及**实时** buff／debuff。
3. 主角死亡弹战报，2.5 秒自动重开；手动关闭可提前。
4. 战斗中打开配装面板改招式，**本场不变**，重开后生效。
5. 抽卡面板：未解锁池显示解锁层数，十连逐件翻，关自动时弹二选一。
6. 邮件逐条领取，领取后按钮变灰。
7. 六个面板互不遮挡战场关键信息，1920×1080 与 2560×1440 下均无溢出。

## 3. M5：验收与交付

### 3.1 12 项实机用例

按 `mvp.md` 第 6 节逐条执行，M2／M3／M4 的验收标准是其子集。M5 的额外要求：

| 项 | 额外要求 |
|---|---|
| 用例 1、2 | 录屏留证，确认出手顺序与源码口径一致 |
| 用例 12 | 连续打通第 1~10 层，中途不重开编辑器 |
| 性能 | 同屏 10 套 Spine 稳定 60 帧，DrawCall 与内存留实测数据 |

### 3.2 打包

`Tools\build.bat` 只做编辑器 DebugGame。M5 需另加一次 `CleanSoftTissue Win64 Development` 打包，验证非编辑器环境下：
- 日志 `print` 正常输出、`print_dev` 被正确编译为空
- 数据表从 `Content` 加载正常（commandlet 生成的资产要随包）
- Lua 脚本随包并可执行

### 3.3 收口

- 删掉 `Config/Csv` 里已废弃的 `DT_Pill`／`DT_DaoBody`／`DT_ShopRule`／`DT_SoloStage` 四张 CSV，同步摘除 `-ImportBattlePack` 分支里对它们的引用（`CleanSoftTissueAssetSetupCommandlet.cpp:760-769`）。
- 清理失效权限节点（6 个已删 Lua + `cls_CleanSoftTissueModule`）——**由用户自己改 yaml**。
- 刷新架构看板与 `prototype_notes.json` 里已过期的战斗与大厅备注。

## 4. 权限门清单

三个里程碑触达的文件均为 `YES` 或未收录（默认 `YES`）；`prototype_permissions.yaml` 当前无 `NO` 条目。

| 里程碑 | 新增文件（默认 YES） | 修改文件（YES） |
|---|---|---|
| M3 | — | `XunDaoLoadoutSubsystem.{h,cpp}`、`XunDaoTypes.h`、`XunDaoScenario.cpp`、`Config/Csv/DT_Equipment_Import.csv` |
| M4 | `Private/Gameplay/XunDao/UI/*`、`Lua/UserWidget/XunDao/*.lua` | `Z_Editor/CleanSoftTissueBakeUICommandlet.cpp`、`Z_Editor/CleanSoftTissueAssetSetupCommandlet.cpp` |
| M5 | `Docs/XunDaoMVP_Acceptance.md`（改写） | `Config/Csv/*`（删 4 张）、`Tools/`（新增打包脚本） |

**注意**：`UCleanSoftTissueBakeUICommandlet` 与 `UCleanSoftTissueAssetSetupCommandlet` 的备注明确写了「只烤控件树、不注入任何逻辑节点」，M4 必须守住这条。

## 5. 明确不做

- 不做存档、不做 Steam、不做付费抽卡、不做体力、不做境界、不做转世、不做战斗加速、不做主动回退低层、不做战报配装建议（全部来自 `mvp.md` 禁令）。
- 不做《寻道大千》的精怪／神通／内丹／化形／打造任一系统。
- 不做稀有度 10 档（已定 4 档）。
- 不在 M3 重写经济与抽卡逻辑——已实现且正确，只补接缝。
