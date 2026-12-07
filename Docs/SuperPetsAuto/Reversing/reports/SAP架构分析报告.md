# Super Auto Pets（Spacewood）游戏架构逆向报告

> 分析对象：Steam 版 Super Auto Pets（Team Wood 开发，内部代号 Spacewood）
> 方法：Il2CppDumper（v39 fork 源码编译）→ dump.cs / DummyDll / stringliteral.json
> 产物位置：H:\sap-reversing\dump\

## 1. 技术栈

| 层 | 技术 |
|---|---|
| 引擎 | Unity 6（IL2CPP，metadata v39），URP 渲染 |
| UI | TextMeshPro + UGUI + Febucci 文字动画 |
| 网络 | Best HTTP/2 + Socket.IO（BestHTTP.SocketIO3） |
| 存档 | Easy Save 3（ES3Types，184 个类型适配类） |
| 平台 | Steamworks.NET + Unity IAP + Unity Analytics/Localization |
| 工具 | QFSW Quantum Console（调试控制台）、DOTween、Master Audio、ProCamera2D |

## 2. 顶层架构：无头核心 + Unity 壳

代码组织（dump.cs 中 Spacewood.* 共 70+ 命名空间，核心如下）：

```
Spacewood.Core            ← 纯 C# 游戏逻辑（无 Unity 依赖，可服务端复用）
 ├─ Models                ← 数据模型：BoardModel/MinionModel/ItemModel/BattleModel...
 ├─ Models.Abilities      ← 能力系统：Triggers(80+) / Effects / Conditions / Parameters
 ├─ Actions               ← 玩家动作：Board/Deck/Spells/Minions/Build/Battle/User
 ├─ Actions.Resolver      ← 战斗解析器：Systems + Mutators（类 ECS）
 ├─ DTO                   ← 网络传输对象
 ├─ Enums / Constants / Extensions / Utility / Logging
Spacewood.Unity           ← 表现层（MonoBehaviour）
 ├─ Views / UI / MonoBehaviours.Board(.RenderSystems/.RenderAggregators)
 ├─ MonoBehaviours.Build(Hangar) / Battle / Menu
Spacewood.Scripts         ← 通用工具/单例/编码器
SpacewoodCore.*           ← 早期/平行命名空间（Models.Playback/Calculator/Damage/Replay...）
```

字符串常量泄露了原工程目录：`Assets/Spacewood/SpacewoodCore/Actions/Resolver/`，
可佐证 Core 层与 Resolver 子系统的真实文件组织。

## 3. 战斗系统（最核心的发现）

**确定性种子驱动模拟，无帧同步，服务器/客户端跑同一份代码。**

核心类 `Spacewood.Core.Actions.Resolver.BoardResolver`：

```csharp
// 对战入口：双方阵容 + 主种子 → 完整战斗
public BattleState Run(BoardModel playerBoard, BoardModel opponentBoard,
    int masterSeed, BattleUserModel player, BattleUserModel opponent, bool MirrorOpponentShip)

// 玩家个人种子 = f(用户ID, 主种子)，双方种子不同但确定
public static int CalculateUserSeed(Guid userId, int masterSeed)

// 完整战斗事件流（迭代器，逐事件产出）
public IEnumerable<BattleState> ProcessBattle(BoardModel board, int masterSeed,
    int playerSeed, int opponentSeed)

// 单事件回放
public IEnumerable<IBoardEvent> PlayEvent(IBoardEvent e, BoardModel board, int seed)

// 防作弊校验：系统级随机数哈希对账
private List<RandomRoll> CalculateBattleSystemsHash(out int endRoll)

private const int MAX_ITERATIONS = 10000;  // 死循环保险
```

架构模式：
- `BoardSystemCoordinator` 持有 `List<IBoardSystemCoordinator>`（有序系统管道）
- 系统基类 `BoardSystem<T>`，每个系统消费/产出 `IBoardEvent`
- `BoardEvent`/`BoardEventBuilder<T>`：事件流是战斗的唯一事实来源（战斗回放免费获得）
- 战斗阶段枚举 `BattlePhase`、结果 `BattleOutcome`、状态 `BattleState`
- 关键 Systems（源码路径泄露）：AbilityDamageSystem、ActivateAbilityDoSystem、
  ActivateAbilityTrySystem、ForceActivateAbilitySystem、TradePhaseSystem、TriggerAbilitySystem
- 关键 Mutators：DamageAttempt、GiveMinionBuff、OfferChoices、OfferHardRelics、Perk、
  PlayMinion、PlaySpell、RollPriority、RollShop、ShuffleMinions、ShuffleStats、SortMinions、
  StackMinion、StartTurn、StealMinion、StealSpell、TransformMinion、ChangeMinionMana

## 4. 能力系统（内容扩展性的关键）

数据驱动，三层结构（命名空间 Spacewood.Core.Models.Abilities）：

- **Triggers（约 50 种，枚举 `TriggerEvent` 驱动）**：
  Attack / BeforeAttack(Early) / BeforeDeath / BeforeRoll / BeforeSell / BeforeTransform /
  BuffGained / Charged / Composite / Death(Early) / EmptyFriendlyFront / EndTurn / ExpGained /
  Flung / GoldSpent / HealthGained / Hurt(Early) / Infront / Kill / Levelup / LostAttack /
  ManaGained / PerkGained / PerkLost / PetActivated / PlayMinion / PlaySpell / PlayedSpellOn /
  Pushed / Roll / Sell / SpendAttack / SpendHealth / StartBattle(Before/Ended) / StartTurn /
  Summon / Transform / UpgradeShopTier / AllEnemiesFaint / AllFriendsFaint / Aura /
  StockMinions ...
- **Effects**（79 个类）：能力做什么（伤害/增益/召唤/变形...）
- **Conditions**（38 个类）：触发条件过滤
- **Parameters**（71 个类）：数值参数

## 5. 商店/经济循环

- `MinionCatalogue*`（14 个子类）：商店出货池规则（Shop/TeamCopy/TargetCopy/SelfCopy/
  PreviousEnemies/PreviousSurvivors/HardRelics/Memory/ReplaceShop...）
- `MinionTemplate`/`ItemTemplate`：宠物/食物模板（ScriptableObject `MinionAsset` 承载表现资源）
- `BoardFreeze`/`BoardOrder`/`MinionShopBonus`/`MinionStackRule`：冻结/排队/加成/叠加规则
- 经济 Mutator：RollShop、GoldSpent、GainReward

## 6. 网络与反作弊

- 通信：BestHTTP Socket.IO（`/socket.io/`，命名空间 `spacewood-api`）
- 同步模型：服务器只发 `masterSeed + 双方 BoardModel 快照`，客户端本地跑 BoardResolver
  得到整场战斗，`CalculateBattleSystemsHash` 对账校验，双方结果不一致可回滚/举报
- 回放：`ReplayModel`/`PlaybackModel`/`PlaybackManager`（UI 有 PlaybackTimeline/Cursor/Controls）
- `/Spacewood/SerializedBoards`：序列化阵容的传输端点

## 7. 给你开发类似对战游戏的建议

1. **逻辑/表现分离是第一原则**：游戏规则做成无头纯 C# 库（像 Spacewood.Core），
   Unity 只是渲染壳。这样服务器可直接复用同一 DLL 跑权威模拟。
2. **战斗用"种子 + 阵容快照"同步**：不要帧同步也不要命令流。服务器生成 masterSeed，
   双端各自确定性模拟，用随机数哈希对账。带宽极小、天然有回放、反作弊校验免费。
3. **战斗内部用类 ECS 系统管道**：有序 System 列表逐个消费事件流（IBoardEvent），
   新玩法=加新 System/Mutator，不改旧代码。
4. **能力系统做成 Trigger→Condition→Effect 数据驱动**：50 种触发器 × 79 种效果 ×
   38 种条件的组合，配合 Catalogue 出货池，才能低成本堆出几百只宠物。
5. **事件流即回放**：战斗过程就是 IBoardEvent 序列，Playback 系统零额外成本。
6. **随机数分层**：masterSeed → 派生 userSeed → 各 System 独立 RNG 流，
   任何一层都可复现、可校验。
7. 保险丝：MAX_ITERATIONS=10000 之类的硬上限必须有，防止能力组合死循环。

## 8. 产物清单（H:\sap-reversing\dump\）

- dump.cs（38MB，全类型定义+方法签名+字段偏移）
- il2cpp.h（67MB 结构体头文件，配合 IDA/Ghidra 脚本可看实现细节）
- script.json（126MB，函数地址→C# 名称映射，导入 IDA/Ghidra 直接出符号）
- stringliteral.json（2.5MB 全部字符串常量）
- DummyDll/（117 个还原 DLL，可用 ILSpy/dnSpy 打开浏览类型层级）
- namespaces.txt（666 个命名空间频次统计）

工具链（H:\sap-reversing\tools\）：Il2CppDumper v39 fork 源码编译版（net9.0）。
要看某个系统的具体实现逻辑（IL 级），用 script.json + Ghidra/IDA 加载 GameAssembly.dll。
