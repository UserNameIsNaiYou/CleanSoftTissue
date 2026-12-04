# Plan：M0 + M1 施工清单（Go权威战斗服务端 + UE纯战报演出管线 + 演武测试切换与旧GAS退役）

> 记录时间：2026-12-04。读者：人 + AI。状态：已完成。
> 依据文档：`AGENTS.md`、`Docs/Decisions/ADR_0008_轻联网三玩法与服务端战报演出架构.md`、`Docs/grill-me/Plan_OnlineSAPArchitecture.md`。

---

## 一、施工目标

按`ADR_0008`落地**M0 + M1**里程碑，实现全项目战斗收口到“唯一Go服务端权威结算 + 唯一UE客户端战报演出播放器”：

1. **M0（配置真源 + Go服务端骨架）**：补齐`Game/Config/Csv/`共享配置源，搭建仓库根`Server/` Go轻服务端骨架并直读全部CSV校验通过。
2. **M1-A（Go权威战斗模拟器）**：在Go服务端实现与既有规则等价的确定性战斗模拟器，暴露`GET /health`与`POST /api/debug/simulate`。
3. **M1-B（UE5客户端网络模块 + 纯战报演出管线 + 演武测试切换）**：引入UE原生`HTTP`/`WebSockets`模块，拆出纯舞台组件与纯战报播放器，将现有演武测试（`ACleanSoftTissueScenarioBattle` + `WBP_BattleHUD.lua`）切至服务端战报演出，正式放开暂停、1x/2x/3x倍速与一键跳过。
4. **M1-C（减法退役）**：彻底清理客户端实时GAS战斗演算代码，消除双边维护。

---

## 二、前置条件与硬性约束

- **本机环境前置**：需先在本机安装Go编译器（确认`go version`可用），方可编译与运行`Server/`。
- **权限门核对**：已核对`Docs/Architecture/prototype_permissions.yaml`，全部128个节点当前均为`YES`，无`NO`节点阻塞。
- **硬红线**：
  - 严禁修改`Game/Plugins/`与手改任何`.uasset`；严禁修改`AGENTS.md`与`prototype_permissions.yaml`。
  - 保留`ACleanSoftTissueScenarioBattle`类名、父类与`Scenario.Battle`注册，确保既有`BP_CleanSoftTissueScenarioBattle`蓝图零损坏。
  - `WBP_BattleHUD.lua`直接复用既有控件名（含`Btn_Pause`、`Btn_Sp2`、`Btn_End`），不改动UMG蓝图。
  - C++严格遵守`AGENTS.md`规范：`Public/`相对路径`#include`、`print`/`print_dev`纯ASCII英文日志、公共头零UnLua/SpinePlugin、`//`后不加空格、中文全角标点、脚本使用`%~dp0`禁止硬编码绝对路径。

---

## 三、改动范围与涉及文件

### 3.1 M0：共享CSV配置源与`Server/`骨架

- **修改**：
  - `Game/Config/Csv/DT_Trick_Import.csv`：新增`ShopTier`列（普攻/反击/死亡/灵宠技填`0`，12门主动大招按品质梯次填`1~4`）；清空`Battle.Trick.Active.ZhanXian`的`LuaModulePath`，将其按自身已损生命比例动态放大直伤（150%~250%）+命中附加2回合30%攻击灼烧DoT（`BuffId=9201, MaxStacks=3`）收口为纯数据原子配置。
- **新增配置表**：
  - `Game/Config/Csv/DT_Pill_Import.csv`：丹药表（`Name,PillTag,DisplayName,ShopTier,Price,StatTag,AddFlatValue,IconPath`），覆盖`ShopTier 1~5`的攻元丹/御元丹/血元丹/疾元丹（价格`2`）。
  - `Game/Config/Csv/DT_ShopRule_Import.csv`：统一商店等级`1~5`规则（`Name,ShopTier,UnlockTurn,SlotCount,RollCost,FreeRollsPerTurn,TurnGold,TierWeightsJson,StarMultipliersJson`），每2回合升1级、每回合10金、1次免费刷、5格商店、星级倍率万分比`10000/15000/22000`。
  - `Game/Config/Csv/DT_SoloStage_Import.csv`：单机爬塔第`1~15`回合预设AI/Boss关卡配置，引用`DT_Character_Import.csv`与`DT_Pet_Import.csv`中的真实Tag。
- **新增Go服务端工程（纯标准库，零CGO依赖）**：
  - `Server/go.mod`（`module cleansofttissue/server`）
  - `Server/cmd/server/main.go`（`-addr`默认`127.0.0.1:18080`，`-csv`默认`../Game/Config/Csv`，提供`GET /health`与`POST /api/debug/simulate`）
  - `Server/internal/config/*.go`（直读8张CSV并解析UE DataTable特有的`(TagName="...")`、`(Attack=...,...)`与`((EffectType=...,...),...)`格式，启动自检校验）
  - `Server/scripts/run_local.bat`（纯ASCII，用`%~dp0`定位仓库根一键启动本地服务端）

### 3.2 M1-A：Go权威战斗模拟器

- **新增**：`Server/internal/battle/*.go`
- **规则对齐清单**：
  - 独立确定性随机源`rand.New(rand.NewSource(seed))`（未传seed时服务端生成并回传），加`MaxIterations = 10000`死循环保险。
  - 速度路程队列：`RoundDistance = 10000.0`，`RemainingTime = 10000.0 / Speed`；优先级：剩余时间优先→立即插队优先→死亡最优先→入队序号优先；跨回合先推存活单位`RoundStart`周期Buff/DoT，再触发`OnRoundStart`被动与灵宠间隔插队；超过`RoundCap`判`Timeout`（Enemy胜）。
  - 伤害公式：平滑乘法防御`Attack * (MulBps/10000) * (61500 / (61500 + max(0, Defense)))`；暴击倍率`max(10000, 15000 + CritDamageBonus - CritDamageReduction) / 10000`；最终增减伤乘区下限`0.1`；灵宠伤害按主人实时攻击与灵兽增减伤乘区计算；伤害`max(1, floor(Damage))`。
  - 六维六抗万分比判定（攻方减守方抗性钳制`[0, 10000]`）：暴击优先于闪避；连击上限5击且每击后概率减半；反击立即插队不充能不连击不二次反击；击晕施加`Battle.State.Stunned`（`OwnerAction`消耗1次出手）；吸血吃`HealBonus`。
  - 能量机制：`MaxEnergy = 10000`，普攻首击充能`2000`，受击按`min(5000, (HpLoss / MaxHp) * MaxEnergy)`充能，满能大招立即插队扣除`EnergyCost`且不替代普攻队列。
  - 全量支持8类原子原语、9类被动时机、`MaxTriggerCount`、Buff叠层/刷新/延长与斩仙剑诀动态缩放。
  - 产出严格对齐`Plan_OnlineSAPArchitecture.md §5.3`的`BattleReplayPacket` JSON，含`*_after`权威血/盾/能/状态终值。

### 3.3 M1-B：UE5客户端网络模块 + 战报播放器 + 演武测试切换

- **修改**：
  - `Game/Source/CleanSoftTissue/CleanSoftTissue.Build.cs`：`PublicDependencyModuleNames`新增`"HTTP"`、`"WebSockets"`。
  - `Game/Source/CleanSoftTissue/Public/Gameplay/CleanSoftTissueConfigRows.h`：移除对`UCleanSoftTissueBattleGA`的引用，新增`ShopTier`与`FPillConfigRow`/`FShopRuleConfigRow`/`FSoloStageConfigRow`行结构。
  - `Game/Source/CleanSoftTissue/Public/Gameplay/Battle/Framework/Visual/CleanSoftTissueBattleEffectActor.h`与对应`.cpp`：重开清理绑定改为`UCleanSoftTissueBattleStageComponent*`（兼容空指针）。
  - `Game/Source/CleanSoftTissue/Public/Gameplay/Battle/CleanSoftTissueScenarioBattle.h`与对应`.cpp`：保留类名与Lua写入接口，内部改为持有`BattleStageComponent` + `BattlePlaybackComponent`；`BeginBattle()`序列化`PendingStartBattleData`发至`POST /api/debug/simulate`，收到战报后调用`PlayReplay`；请求失败时打`Error`日志并通知HUD展示错误结算。
  - `Game/Source/CleanSoftTissue/Lua/UserWidget/Battle/WBP_BattleHUD.lua`：改为订阅`BattlePlaybackComponent`委托（不再绑定GAS `ASC`或`BattleComponent`）；取消隐藏`Btn_Pause`与`Btn_Sp2`，接入暂停/继续、`1x/2x/3x`倍速循环，以及`Btn_End`跳过直达结算。
  - `Game/Source/CleanSoftTissue/Private/Z_Editor/CleanSoftTissueAssetSetupCommandlet.cpp`：移除无用的`CleanSoftTissueBattleFlowComponent.h`包含。
- **新增**：
  - `Game/Source/CleanSoftTissue/{Public,Private}/Base/Support/Network/CleanSoftTissueNetworkTypes.h`、`CleanSoftTissueNetworkSubsystem.{h,cpp}`（`UGameInstanceSubsystem`，默认`http://127.0.0.1:18080`，提供异步`PostJson`/`GetJson`，`Base`层零`Gameplay`依赖）。
  - `Game/Source/CleanSoftTissue/{Public,Private}/Gameplay/Battle/CleanSoftTissueBattleReplayTypes.{h,cpp}`（`FBattleReplayPacket`/`FBattleReplayStep`/`FBattleReplayOutcome`/快照结构与JSON反序列化）。
  - `Game/Source/CleanSoftTissue/{Public,Private}/Gameplay/Battle/CleanSoftTissueBattleStageComponent.{h,cpp}`（抽离正交相机、水墨背景板、隐藏`DefaultPawn`、双方主角与灵宠Spine生成/站位/朝向、按Tag查询与清场）。
  - `Game/Source/CleanSoftTissue/{Public,Private}/Gameplay/Battle/CleanSoftTissueBattlePlaybackComponent.{h,cpp}`（纯战报演出播放器：消费`steps`驱动Spine动作与`show`帧回调、特效、受击、血/盾/能/状态更新、飘字反馈，支持`1x/2x/3x`倍速、暂停与`SkipToEnd`）。

### 3.4 M1-C：减法退役客户端实时GAS战斗结算（全部`YES`权限）

在M1-B接通后，彻底删除以下旧文件（保留`Base/`层通用`ACleanSoftTissueUnit`/`ASC`/`UnitAttributeSet`与`CleanSoftTissueBattleGameplayTags.{h,cpp}`）：
- `Game/Source/CleanSoftTissue/{Public,Private}/Gameplay/Battle/Abilities/*`（5个GA，共10文件）
- `Game/Source/CleanSoftTissue/{Public,Private}/Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattle{GA,AttributeSet,DamageExec,DamageGE,HealShieldGE,BuffStatGE}.{h,cpp}`（12文件）
- `Game/Source/CleanSoftTissue/{Public,Private}/Gameplay/Battle/Framework/Common/CleanSoftTissueBattleHelper.{h,cpp}`（2文件）
- `Game/Source/CleanSoftTissue/{Public,Private}/Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.{h,cpp}`（2文件）
- `Game/Source/CleanSoftTissue/{Public,Private}/Gameplay/Battle/CleanSoftTissueBattleFlowComponent.{h,cpp}`（2文件）
- `Game/Source/CleanSoftTissue/Lua/gameplay/battle/skills/dispatcher.lua`、`hero_zhanxian_ult.lua`（2文件）

---

## 四、验收标准

遵循`AGENTS.md`验收约定（无需编写/运行自动化测试，按约定配置编译通过，运行效果由用户进编辑器实测）：

1. **Go服务端构建与接口自检**：
   - 在`Server/`运行`go build ./cmd/server`零错误通过。
   - 运行`Server/scripts/run_local.bat`启动无报错，`GET http://127.0.0.1:18080/health`返回200，`POST http://127.0.0.1:18080/api/debug/simulate`返回结构完整、含步骤流与权威结果的战报JSON。
2. **UE5客户端编译**：
   - 在仓库根运行`Tools\build.bat`（`CleanSoftTissueEditor Win64 DebugGame`）零错误通过。
3. **看板与权限收口**：
   - 在仓库根运行`python Docs/Architecture/architecture_board.py`刷新`Docs/Architecture/ArchitectureBoard.html`。
   - 运行`git status --short`核对全部改动文件均未越界，完整汇报改动清单。
4. **用户进编辑器实测**：
   - 启动本地Go服务端后进入UE编辑器演武测试，自由选宠/选招式/选秘术/选怪开战，验证战报演出、血条/护盾/能量/暴击/闪避/灼烧/眩晕/灵宠/特效、暂停、1x/2x/3x倍速与跳过结算全部符合预期。
