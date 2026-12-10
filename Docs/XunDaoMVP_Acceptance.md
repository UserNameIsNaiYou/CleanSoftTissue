# 《寻道挂机》MVP 验收自检表

> 记录时间：2026-12-11。
> 读者：人（项目负责人）与 AI。
> 状态：生效。
> 依据：`mvp.md` 第 6 节 12 项。本文档只记录**代码级与命令级自检**结果；按 `AGENTS.md`，运行效果由负责人在编辑器 Play 模式实机确认，AI 不代跑自动化测试。

## 一、前置动作（已执行完毕）

| 步骤 | 命令 | 结果 |
|---|---|---|
| 1. 编译 | `Tools\build.bat` | `Result: Succeeded` |
| 2. 八张表入引擎 | `UnrealEditor-Win64-DebugGame-Cmd.exe <uproject> -run=CleanSoftTissueAssetSetup -ImportXunDaoTables -unattended -nullrhi` | `ImportXunDaoTables finished tables=8 failCount=0` |
| 3. 十个面板烤制 | `-run=CleanSoftTissueBakeUI -unattended -nullrhi` | 13 个 WBP `save ... -> OK`，`Success - 0 error(s)` |
| 4. UI 注册表 | `-run=CleanSoftTissueAssetSetup -RebuildUIList -unattended -nullrhi` | `UIList rebuilt rows=12` |
| 5. 打包 | `Tools\package.bat` | **阻塞**，见第七节 |

导入行数：`DT_Character` 18、`DT_Pet` 12、`DT_Trick` 32、`DT_Occultism` 60、`DT_BattleEffect` 10、`DT_Floor` 10、`DT_Equipment` 12、`DT_GachaPool` 4。

## 二、十二项自检

| # | 验收项 | 实现位置 | 代码级自检 | 备注 |
| --- | --- | --- | --- | --- |
| 1 | 开局与 Spine 表现 | `ACleanSoftTissueGameMode::InitializeScenarios` 启动 `Scenario.XunDao`；`AXunDaoScenario::StartFloorBattle` | 就绪 | 能量由 `InitializeUnitAndBattleAttributes` 写 0；八表齐备后 `BuildEnemyFormation` 才查得到第 1 层 |
| 2 | 原速度与回合上限 | `UCleanSoftTissueBattleFlowComponent`（`RoundDistance=10000`、`MaxRound`、`:649-654` 超时判敌胜） | 就绪 | 口径与 `bab688b^` 一致 |
| 3 | 5v5 队列与自动前补 | 槽位数组、`PruneDeadSlots`、`RefreshSlotLocations`；灵宠前后由快照 `PetPosition` 决定 | **待修** | `PruneDeadSlots` 用 `RemoveAllSwap`，前补后槽位顺序会被打乱 |
| 4 | 召唤插队与 5 上限 | `SummonUnit`、`SummonUnitByConfigID`、`EXunDaoSummonInsert`、`GetAliveUnitCount>=5` 忽略 | **待修** | 上限校验存在，但 `BattleUnits` 只在开战前 `Reset`，召唤标签全程不复用，单场最多召 4 次 |
| 5 | 能量与 5 类招式 | `ChargeAttackerEnergy`／`ChargeTargetEnergy`、`UCleanSoftTissueBattleActiveSkillGA`、`TargetCount` 群攻 | 就绪 | 五类由原子效果组合，`TargetCount>1` 走 `BattleHelper.cpp:952-960` |
| 6 | 3 类秘法与防循环 | `UCleanSoftTissueBattlePassiveGA`、`bHpThresholdArmed` 边沿防抖、`Damage.Indirect` | 就绪 | 反制伤害带 `Battle.Damage.Indirect`，不触发受击事件与吸血 |
| 7 | 查怪与 2-3s 战报重开 | `AXunDaoScenario::HandleBattleResultReturned`（`AutoRetrySeconds=2.5`）、`BuildBattleReport` | **待修** | 斩首判定不看死者阵营（`:1189`），敌方主角先死会判我方负；`ClearPreviousBattle` 未复位战报数据，第 2 场起累加 |
| 8 | 灵光双来源与模拟离线 | `UXunDaoEconomySubsystem`（0.5s ticker、`NotifyFloorCleared` 首通、初始化邮件=100×单抽价）、`WBP_XunDaoMail` 逐条领取 | 就绪 | 新增 `GetOfflineMailAt` 供 Lua 读单封邮件 |
| 9 | 4 池解锁与软保底 | `UXunDaoGachaSubsystem`、`WBP_XunDaoGacha` | 就绪 | 解锁层 `0/1/2/3`，软保底 50 抽 |
| 10 | 装备替换与自动装配 | `EvaluateEquipment`／`IsStrictlyBetter`、`WBP_XunDaoEquipDecision` | 就绪 | 全 `>=` 且至少一项严格 `>` |
| 11 | 升星与灵宠 | `UnlockOrStarUpSkill`／`UnlockOrStarUpSecretArt`／`UnlockPet` | **待修** | `StarDamageScale` 已算出但战斗无消费点，升星当前不影响伤害 |
| 12 | 临场换装快照与 10 层 | `BuildBattleSnapshot`、`AXunDaoScenario` 层数推进 | 就绪 | 快照在开战时冻结，UI 改动只写编辑态 |

## 三、界面清单（本次烤制）

| UIList 键 | 资产 | 用途 |
| --- | --- | --- |
| `MainShell` | `WBP_MainShell` | 主壳，进场景即拉起挂机页 |
| `XunDaoHud` | `WBP_XunDaoHud` | 挂机页：数据带、战场占位、本场侧栏、主角条、五个入口 |
| `XunDaoGacha` | `WBP_XunDaoGacha` | 抽卡页：四池分页、海报、概率与保底、单抽十连 |
| `XunDaoEquip` | `WBP_XunDaoEquip` | 装备页：12 部位与属性汇总 |
| `XunDaoSkill` | `WBP_XunDaoSkill` | 招式页：当前招式与五行切换 |
| `XunDaoArt` | `WBP_XunDaoArt` | 秘术页：三个秘法槽与已拥有列表 |
| `XunDaoPet` | `WBP_XunDaoPet` | 灵宠页：出战唯一一只与前后站位 |
| `XunDaoMonsterDetail` | `WBP_XunDaoMonsterDetail` | 查怪浮窗 |
| `XunDaoBattleReport` | `WBP_XunDaoBattleReport` | 失败战报弹窗 |
| `XunDaoEquipDecision` | `WBP_XunDaoEquipDecision` | 装备二选一弹窗 |
| `XunDaoMail` | `WBP_XunDaoMail` | 离线邮件弹窗 |
| `GM` | `WBP_GM` | 调试面板 |

## 四、GM 命令（UI 之外的验收通道）

| 命令 | 参数 | 作用 |
| --- | --- | --- |
| `GM.XunDao.Info` | 无 | 打印层数、灵光、最高层、产出、邮件数、四池解锁与保底 |
| `GM.XunDao.Floor` | Floor | 跳到指定层并立即重开 |
| `GM.XunDao.Spirit` | Amount | 直接发放灵光 |
| `GM.XunDao.Pull` | Pool(0~3), Count | 按池抽卡 |
| `GM.XunDao.GenerateMail` | PullCount | 生成一封模拟离线邮件 |
| `GM.XunDao.ClaimMails` | 无 | 领取全部未领取邮件 |
| `GM.XunDao.AutoEquip` | Enable | 开关自动装配 |

## 五、实机验收建议顺序

1. 进 Play，确认第 1 层自动开打、双方 Spine 正常、主角能量从 0 增长。
2. 观察前排阵亡后后排前移、召唤按 Front/Middle/Back 插入。
3. 能量满时确认主角自动放招式并归零。
4. 故意让主角死亡，确认 2.5 秒后自动重开且战报数据合理。
5. `GM.XunDao.Floor 5` 验证第 5 层 Boss 卡点；`GM.XunDao.Floor 10` 验证通关与 `maxCleared=10`。
6. 打开抽卡页，逐个池子验证解锁、单抽与十连、软保底计数。
7. 打开装备页验证 12 部位；关自动装配后抽到同部位应弹二选一。
8. 打开招式／秘术／灵宠页，切换后确认「下一场生效」而本场不变。

## 六、已知缺口

- 第 3、4、7、11 项的自检结果为**待修**，对应 `Docs/grill-me/Plan_M2_XunDaoBattle.md` 的 S1~S3 与 `Plan_M3M4M5_XunDaoDelivery.md` 的 M3-2。
- `WBP_BattleHUD.lua`（972 行）仍绑已删的 `BattlePlaybackComponent`，已从 `DT_UIList` 摘除，不会再被创建；文件本身待随下次清理删除。
- 十套 Spine 同屏性能未实测。
- 验收自检表只覆盖代码与命令层面，运行效果仍需负责人实机确认。

## 七、打包阻塞（M5 未闭合项）

`Tools\package.bat` 已就位，但两次尝试均在规则生成阶段失败，根因在 UnLua 插件的第三方 Lua 预编译库与本机环境，**不在本项目源码**：

| 现象 | 证据 | 归属 |
|---|---|---|
| `lib-c\Win64\Release\` 只有 `Lua.lib` 与 `Lua.exp`，缺 `Lua.dll` | 该目录实际文件清单；`GetConfigName()` 把 Development 映射为 `Release` | `Game\Plugins\UnLua`（插件资产） |
| 检测到缺 DLL 后回落去跑 CMake，而本机 `cmake` 不在 PATH | 日志 `'cmake' 不是内部或外部命令` → `DirectoryNotFoundException ...\lua-5.4.3\build\Release` | 本机环境 |
| 换 `-clientconfig=DebugGame` 仍失败 | UAT 的 `-build` 阶段按 target 默认配置取 `Release`，`clientconfig` 只影响 cook 与 stage | 同上 |

**解锁需要用户批准其一**：

1. 在 `Game\Plugins\UnLua\Source\ThirdParty\Lua\lua-5.4.3\lib-c\Win64\Release\` 补一份 Release 版 `Lua.dll`（与同目录 `Lua.lib` 同源编译）。
2. 把 Visual Studio 自带的 CMake 加进 PATH，允许插件自行从源码构建 Lua——该过程会在 `Game\Plugins\` 下写文件。

按 `AGENTS.md`，`Game/Plugins/` 下任何改动都需用户明确批准，因此此项停在报告阶段，未做任何修改。
