# Super Auto Pets 对局全流程架构逆向报告
## （从0进入对局 → 数个战斗回合 → 结束对局）

> 逆向来源：dump.cs（38MB 全类型定义）+ stringliteral.json（11.9万条字符串常量）+ enums.txt
> 关键类行号索引：H:\sap-reversing\dump\class_locations.txt
> 本文所有类名/端点/字段均来自真实逆向数据，可直接用于复刻设计

---

## 0. 一图总览

```mermaid
sequenceDiagram
    participant C as 客户端(Unity)
    participant S as 服务器(SignalR Hub + REST)

    C->>S: steam/login 或 user/register-guest（拿JWT）
    C->>S: 建立 match/hub 长连接（SignalR）
    C->>S: versus/queue（排位）或 arena/queue（异步）
    S-->>C: Hub推送 MatchChanged(UserMatchModel)
    Note over C: 进入 BuildMain 建船界面<br/>BoardState: PickCaptain→PreBuild→Build→ChooseName→Ready

    loop 每个回合（TurnDuration 倒计时内）
        C->>S: build/start（StartTurn）
        S-->>C: StartTurnResponse{Seed, Hash, 新商店}
        loop 商店操作（可0~N次）
            C->>S: build/roll | build/play-minion | build/sell<br/>build/play-spell | build/Stack-minion | build/choose
            Note right of S: 服务器校验 BoardHash<br/>跑 BoardResolver Mutator<br/>返回新 BoardModel+Seed+Hash
            S-->>C: BuildResponse{Seed, Hash}
        end
        C->>S: build/commit（锁定阵容）
        C->>S: build/end（EndTurn）
        S-->>C: EndTurnResponse{Event, NewBoardState}
    end

    Note over S: 全员 Ready 或超时<br/>服务器用 BoardResolver.Run(双方阵容,masterSeed)<br/>预解析出 BattleModel{Outcome, ResultingBoard}
    S-->>C: Hub推送 → 客户端 GetBattleAsync
    Note over C: BattleController.SetupServerBattleAsync<br/>本地确定性重放事件流（种子驱动）
    C->>S: versus/next回合 → CurrentTurn++<br/>败者 Losses++，生命耗尽即淘汰
    Note over S: 只剩最后一人/一队 → match_over
    S-->>C: 结算：Rank变化(初始1500)、PointsGained、奖励
    C->>S: product/claim 或 ClaimAllRewards
```

---

## 1. 阶段一：从 0 到进入对局

### 1.1 身份认证（Auth）
| 环节 | 实现 |
|---|---|
| 登录方式 | `SteamLoginRequest`（Steam 平台）/ `RegisterGuestAsync`（游客）/ `LoginAsync`（邮箱密码） |
| 凭据 | `LoginResponse.Auth`（JWT），本地 ES3 加密存储：`SAP_Auth.es3`、`SAP_Session.es3`（ServiceWebGlobal 内置混淆密码常量） |
| 刷新 | `RefreshAsync`（user/refresh） |
| 通信门面 | `Service : MonoSingleton<Service>`（UI 层）→ `ServiceWeb`（单例，真正干活的） |

### 1.2 实时通道建立
- `ServiceWeb.StartHubAsync()` → 连接 **SignalR Hub**，路由字符串 `"match/hub"`（BestHTTP.SignalRCore，不是 Socket.IO 直连对战，Socket.IO3 是库自带但主流程走 SignalR）
- Hub 推送三类对局事件（客户端 Handler 实证）：
  - `HandleMatchChanged(UserMatchModel)` — 对局状态更新（核心推送）
  - `HandleMatchChangedPlayerCount(UserMatchChangeVersusPlayerCount)` — 人数变化
  - `HandleMatchRemoved(UserMatchRemoved)` — 对局失效/被踢（配 KickedParticipations）
- 兜底轮询：`SyncManager : MonoSingleton`（字段实证）：
  - `SyncUserPerSecond` / `SyncMatchPerSecond` 定时调 `CheckUser()` / `CheckParticipation()`
  - `SetParticipation(Guid)` — 进入对局后聚焦轮询该 Participation
- 断线重连：`RestartHub/StopHub/HandleHubReconnecting`，UI 有 `ServiceConnectionIcon` 显示状态

### 1.3 匹配排队（三种模式 + 私房）
| 模式 | Mode 枚举 | 排队端点 | 模型 |
|---|---|---|---|
| Versus（排位 PVP） | Versus = 0 | `versus/queue`（QueueVersusRequest：RankedPlayers、RankedTime、mirror） | `UserMatchModelVersus` |
| Arena（异步单机爬塔） | Arena = 1 | `arena/queue` → `arena/ready` | `UserMatchModelArena` |
| BullyRush（霸主冲刺） | BullyRush = 2 | `bullyRush/queue`（带 BullyDifficulty） | `UserMatchModelBullyRush` |
| 私房 Skirmish | — | `versus/create-skirmish` → `versus/join-skirmish` → `versus/start-skirmish` | VersusSettings 全自定义 |

排位 Elo：`GameConstants.StartingRank = 1500`。

### 1.4 对局状态机（双层）
服务器权威的对局层 **`UserMatchState`**：
- `BuildPhase`（建造阶段）→ `WaitingForOpponents`（等待对手/观战）→ `WatchPhase`（看战斗回放）

本地造船流程层 **`BoardState`**：
- `PickCaptain`（选船长宠）→ `PreBuild` → `Build`（自由买宠）→ `ChooseName`（起船名：形容词+名词，PickNameAsync / AutoNameAsync）→ `Ready` → `Complete`

### 1.5 对局全量状态 `UserMatchModelVersus`（字段实证，复刻价值极高）
```csharp
List<UserVersusOpponent> Opponents;   // 对手列表
Nullable<Guid> NextOpponentId;        // 下一场对手（服务器指定）
Nullable<bool> NextOpponentClone;     // 对手是否为幽灵克隆（离线镜像）
Nullable<DateTime> TurnEndTime;       // 本回合截止时刻（服务器时钟）
int MaxLives;                         // 生命上限（败场扣命）
int CurrentTurn;                      // 当前回合数
int ActivePlayerCount / ReadyPlayerCount / MaxPlayerCount;
PackMode PackMode; Nullable<Pack> MatchPack;  // 宠物包规则
RankedPlayers PlayerMode;             // 1v1 / 3v3 等
int TurnDuration;                     // 回合时长
SpectatorMode SpectatorMode;          // 观战设置
Nullable<int> Rank; VersusSettings Settings;
```

---

## 2. 阶段二：回合循环（Build Phase）

### 2.1 回合内状态载体 `BuildModel`（字段实证）
```csharp
Guid Id;                 // BuildId，每个动作请求都带
BoardModel Board;        // 我的棋盘（真正的状态大头）
BoardModel Bullies;      // Bully 模式的对手板
int ChangeCount;         // 服务器侧变更计数（乐观锁）
// JSON 序列化用短键：JsonProperty("Bor")/"Bul"/"AvAd"/"AvNo"/"ChCo" —— 流量优化实证
```

### 2.2 `BoardModel`（一个玩家的全部游戏内状态，字段实证节选）
```csharp
// 对局进度
int Turn; int Gold; int GoldGained; int GoldSpent; int FreeRolls;
int RollsThisTurn; int TransformationsThisTurn;
int LivesMax; int Losses; int LossPoints; LossPointsMode LossPointsMode; int LossCap;
int Victories; int VictoriesMax; Nullable<int> Recovery;   // Recovery=回血机制
int Tier; int TierMin; int BoardCapacity;
// 商店
List<MinionModel> MinionShop; int MinionShopCapacity; List<MinionShopBonus> MinionShopBonus;
List<SpellModel> SpellShop; int SpellShopCapacity; bool ShopAll;
// 棋盘
Grid<MinionModel> Minions; Grid<MinionModel> Relics;   // 宠物格 + 圣物格
// 历史记忆（跨回合机制的数据基础）
BattleOutcome PreviousOutcome; List<MinionEnum> PreviousEnemies;
List<MinionHistory> PreviousSurvivors;                 // 上场幸存者
List<SpellEnum> SpellsPlayedThisTurn; int MinionsPlayedThisTurn; int MinionsSummonedThisTurn;
// 选择（三选一等）
List<ChoiceModel> Choices; List<ChoiceModel> FutureChoices;
// 完整性校验
int Hash;
```

### 2.3 回合动作 = 11 个 REST 端点（字符串实证，全部挂 BuildRequest 协议）
```
build/start          StartTurn   → StartTurnResponse{Seed, Hash, AchievementsUnlocked}
build/roll           RollShop    （花1金刷新商店）
build/play-minion    PlayMinion  (build, minion, Point, aim) 买宠上场/升级
build/play-spell     PlaySpell   (build, spell, aim) 用道具
build/sell           SellMinion  (build, id)
build/Stack-minion   StackMinion (build, minion, targetMinionId) 叠加合成
build/choose         Choose      (build, optionId) 三选一/三选三
build/commit         CommitBoard （锁定阵容，标记就绪）
build/end            EndTurn     → EndTurnResponse{Event:Try<EndTurn>, NewBoardState}
build/name           NameBoard   (adjective, noun, remember)
build/…还有 OrderMinion/ReorderMinion 排序类动作
```

### 2.4 请求协议与防作弊（`BuildRequestData` 字段实证）
```csharp
public class BuildRequestData {
    Guid BuildId;                 // 哪个对局
    int BoardHash;                // 客户端当前棋盘哈希 → 服务器校验防回放/防篡改
    List<BoardOrder> BoardOrders; // 棋盘排序意图
    List<BoardFreeze> BoardFreezes; // 冻结哪些商店位（跨回合保留）
}
// 响应：BuildResponseData { int Seed; Nullable<int> Hash; AchievementCollection; BuildModel DebugModel; }
```
- 每个动作：客户端发意图（动作+参数+哈希），**服务器跑 BoardResolver 的 Mutator 管道**（RollShopMutator、PlayMinionMutator、SellMinionMutator、StartTurnMutator、EndTurnMutator、GiveMinionBuff、OfferChoices、StealMinion、TransformMinion…共 18+ 种，见前报告），算出新 BoardModel 回发
- **客户端不本地算钱/算商店**，只做乐观 UI + 等服务器回包（`HandleDockDesync` 处理失步，`BlockLoadBattle` 防止脏状态进战斗）

### 2.5 回合节奏控制
- 服务器下发 `TurnDuration` + `TurnEndTime`，客户端倒计时渲染（`GlobalFakeVersusTimer` 调试开关）
- 超时未 commit：服务器视为 EndTurn，直接用当前阵容配对
- 所有玩家 Ready（或超时）→ 服务器进入战斗解析

---

## 3. 阶段三：战斗解析与呈现（Turn 末尾）

### 3.1 服务器权威解析（关键架构决策）
`BattleModel`（服务器生成、下发的完整战斗包，字段实证）：
```csharp
Guid Id;                    // battleId
int Seed;                   // masterSeed
BattleOutcome Outcome;      // ★服务器已算好结果：PlayerWon/EnemyWon/Draw/TimeoutDraw
DateTimeOffset ResolvedOn;  // 解析时刻
BattleUserModel User / Opponent;        // 双方名片（名字/吉祥物/入场/嘲讽）
BoardModel UserBoard / OpponentBoard;   // 双方战斗阵容
BoardModel ResultingBoard;  // ★战斗后我的阵容（伤亡结算结果，直接下发）
int EndResult;
```
- 服务器用与客户端**同一份 BoardResolver 代码**（`Spacewood.Core.Actions.Resolver.BoardResolver.Run(playerBoard, opponentBoard, masterSeed, player, opponent, MirrorOpponentShip)`）预解析
- 双方各自种子：`CalculateUserSeed(Guid userId, int masterSeed)` — 同一场战斗双方 RNG 流不同但确定
- 客户端两条路径（BattleController 字段实证）：
  - 常规：`SetupServerBattleAsync(BattleModel battle)` — 用服务器包直接演
  - 本地重演：`SetupBattleAsync(userBoard, opponentBoard, masterSeed, playerSeed, opponentSeed)` — 种子驱动本地确定性模拟（调试开关 `ForceResolveLocal/LocalSeed/ResolveAheadOfTime`、`debug/battle-from-analytics/{0}` 端点）
  - 一致性由确定性模拟保证，`CalculateBattleSystemsHash` 可对账

### 3.2 客户端呈现流程 `BattleController : MonoSingleton`（方法实证）
```
Setup / SetupServerBattleAsync
  → PlayBattleSequence(initialDelay)
      → PlayBattleIntro            入场动画（Mascot/Entrance/Taunt）
      → BattleBoardLoader×2        PlayerLoader / OpponentLoader 载入双方阵容
      → 事件流渲染：BoardEventRendererSystem 链
          （StartTurnRenderer 等，逐个消费 IBoardEvent → 攻击/触发/死亡动画）
      → PlayPostBattleSequence     结算画面
  → 可跳过/加速：Skip、ToggleFastforward(1.35x/2.4x)、ToggleAutoplay（持久化 PersistKey.BattleFastForward/AutoPlay）
  → 调试命令：[Command("restart")] Restart(seed,playerSeed,opponentSeed,flipSides)、flipsides、fast-restart
```
- 战斗内部阶段 `BattlePhase`：StartOfBattle → Trade → Move → Cleanup
- 战斗期间 UI：`UIBattle`、`PlaybackControls`（Rewind/Stop/Auto/Play/Pause/Fast/Skip/Goto —— 战斗天然可回放/可拖动时间轴）

### 3.3 战后状态回写
- 败方：`Losses++`（LossPointsMode 控制扣 1 还是按伤害比，LossCap 封顶），`Recovery` 机制可回血
- 胜方：`Victories++`，发 `HandleRankResponse(UserRankChanged)` / `HandleBullyRankResponse`
- 下一对手：服务器在 Hub 推送里更新 `NextOpponentId`（含 Clone 幽灵对手逻辑）
- 观战标记：`MarkWatched()` / `RequestWatch(UserMatchModel)`（versus/watch、arena/watch）

---

## 4. 阶段四：结束对局

### 4.1 淘汰机制
- 生命制：`MaxLives`（默认按模式），败场扣命（LossPoints），生命 ≤0 淘汰
- `ActivePlayerCount` 递减，剩最后一人/一队 → 对局终局
-中途退赛：`versus/abandon` / `arena/abandon` / `bullyRush/abandon`（UI 入口 SideBar.OnAbandon）；私房另有 `versus/leave`、房主 `versus/kick`、挂机 `versus/poke` 戳醒

### 4.2 终局结算（BattleController 字段实证）
```csharp
MatchOutcome _matchOutcome; int _pointsGained; Nullable<int> _playerPoints/_premiumPoints;
int _matchVictories; Nullable<int> _oldRank/_newRank;   // 排位分变化
bool _matchComplete; List<int> _matchPoints; Dictionary<QuestEnum,int> _questPoints;
Nullable<int> _goalPoints; List<UserProductModel> _claimProduct;  // 待领奖励
```
- 结算面板展示：名次、得分曲线、Rank 1500 基准的升降、任务进度、可领奖励
- 领奖：`product/claim` / `product/claim-all`（ClaimRewardAsync/ClaimAllProductsAsync）
- 排行榜：`leaderboard/ranked/`

### 4.3 战斗回放闭环（免费产品）
- 历史：`history/fetch`（HistoryRequest）→ `playback/history`、`playback/participation`、`playback/result/`
- UI：`LastBattleMenu`（重打 Last Battle / 看 Playback）、`PlaybackManager` + `PlaybackTimelineTurn`
- 数据基础：BattleModel + 种子 → 任意端可完整重现，**回放=零存储成本**（只存种子和阵容）

---

## 5. 本地持久化体系（对局外状态）
`PersistKey` 枚举 106 个键（Spacewood.Scripts.Utilities），分组：
- 对局相关：ArenaDifficulty/ArenaStreak/ArenaCursed/ArenaMirror、RankedVersusPlayers/Time/Mirror、SkirmishTurnDuration/PackMode
- 私房设置 30+ 项：PrivateVersusStartLives/TurnDuration/LifeSystem/HardMode/ShopRewards/LossCap/WackyToy…
- 全局体验：音量/倍速/语言/皮肤/界面缩放/每日循环 GlobalDayCycle
- 载体：Easy Save 3（ES3），184 个类型适配类

---

## 6. 复刻落地建议（按依赖顺序）

1. **先定"服务器权威 + 确定性模拟"双支柱**：动作类请求（买/卖/刷新）走意图+哈希校验，服务器跑 Mutator 管道回发全量新状态；战斗用种子预解析，客户端只负责演。
2. **通道选型**：实时推送用 SignalR（或等价 WebSocket Hub）只推"对局状态变更"一种事件（MatchChanged），轮询做兜底——SAP 证明这一个推送+一个轮询就够撑起整局游戏。
3. **状态分层**：UserMatchModel（对局层，服务器权威）与 BoardModel（玩家层）分开；BuildModel 只装"我 + 可变部分"，JSON 短键压缩（Id/Board→"Bor"）。
4. **回合协议极简**：start/roll/play-minion/play-spell/sell/stack/choose/commit/end 十个端点覆盖全部回合操作，每个都带 BoardHash 防作弊。
5. **战斗包=回放器**：BattleModel{双方阵容+种子+预解析结果+战后的阵容} 一包全含，观战、回放、断线重连全复用同一条渲染管线（事件流）。
6. **淘汰与结算**：生命制 + LossPoints/LossCap + Recovery 三件套；终局只发 Rank 变化和奖励清单，其余客户端本地拼。

## 附：关键类 dump.cs 行号（便于后续深挖）
```
BattleModel 415051 | BoardModel 415360 | BattleState 416579 | BuildModel 417020
UserMatchModelVersus 419488 | GameConstants 454411 | BoardResolver 454963
BoardSystemCoordinator 455103 | UserMatchUtility 462420 | MatchUtility 467771
SyncManager 477909 | PageManager 487447 | Service 488557 | ServiceWeb 491471
BuildMain 503201 | BattleController 510546
```
