# Super Auto Pets 三玩法战斗流程解包报告
## 随机匹配（Versus）· 单机竞技场（Arena）· 霸主挑战（BullyRush）

> 数据来源：dump.cs 类型定义 + stringliteral.json 全部端点字符串 + enums.txt
> 本报告所有字段/常量/枚举均为逆向实证，非推测

---

## 0. 三玩法总览

`Mode` 枚举只有三个值（TypeDefIndex 实证）：
```csharp
public enum Mode { Versus = 0, Arena = 1, BullyRush = 2 }
```

| | Versus 随机匹配 | Arena 单机竞技场 | BullyRush 霸主挑战 |
|---|---|---|---|
| 对手是谁 | 匹配到的真人（1v1 或多人混战） | **其他玩家的历史阵容快照（Ghost 幽灵）** | **官方预设 Boss 阵容**（服务端下发） |
| 生命/回合 | 10 命（可 1~30），败场扣命 | 5 命，10 胜封顶 | 3 命，14 回合+第15回合宝箱 |
| 败场规则 | LossMode=4 (SingleRegain，特殊回合回血) | LossMode=4 (SingleRegain，RegainTurns 回血回合表) | LossMode=1 (Single，一败扣一命) |
| 时钟 | 同步实时或异步（回合 30s~3天，>600s 走异步） | 无回合时限压力（异步对手） | 无（节奏由 Boss 定） |
| 排队端点 | `versus/queue` | `arena/queue` | `bullyRush/queue` |
| 奖励/排名 | Elo（初始 1500）| VictoryPoints 积分 + Rating | Moustache 胡子分 + 周榜 `leaderboard/bully/{0}` |
| 可选参数 | RankedPlayers(Duel/BattleRoyale)、RankedTime(RealTime/Async)、Mirror | Mirror、Difficulty、Cursed(诅咒模式) | BullyDifficulty 七档难度 |

**核心架构结论：三种玩法共用同一套战斗引擎与回合协议，差异全部收敛在"对手从哪来 + 模式常量表"两处。**

---

## 1. 共用骨架（先讲共性）

### 1.1 对局外壳 `UserMatchModel`（三模式统一包装）
```csharp
public class UserMatchModel {
    Guid MatchId; Guid ParticipationId;
    BuildModel Build;               // 我的建船状态（回合内操作载体）
    Nullable<Guid> BattleId;        // 当前待观看的战斗
    Nullable<DateTime> BattleWatchedOn;
    ParticipationState State;       // Play / Ready / Watch / Done / Ghost / ScoreBattle
    MatchState MatchState;          // Queue / Active / Inactive
    Pack Pack; bool WildPack;
    Nullable<int> TurnDuration; int Players; int PlayersMax;
    bool Private; int Version;      // Version = 乐观锁版本号
    Nullable<Guid> OpponentId;      // 当前对手（Arena=幽灵Id，Versus=对手Participation）
    Mode Mode;                      // ★模式标记
    UserMatchModelArena Arena;      // 子模型：Arena 只装 Difficulty
    UserMatchModelVersus Versus;    // 子模型：Versus 的全量对战状态
    UserMatchModelBullyRush BullyRush; // 子模型：只装 Difficulty
}
```
- `UserMatchModelArena` 是**空模型**（字段实证：零字段）——Arena 的对局差异全部在服务器侧，客户端只需要知道"我在打竞技场"。
- `UserMatchModelBullyRush` 只有一个 `BullyDifficulty Difficulty` 字段。
- Versus 子模型最重（见 §2）。

### 1.2 三模式完全共用的回合协议与战斗管线
- 回合动作：`build/start → roll / play-minion / play-spell / sell / Stack-minion / choose → commit → end`（全模式一致）
- 战斗解析：服务器预解析出 `BattleModel{双方阵容+masterSeed+Outcome+ResultingBoard}`，客户端确定性重放（见上一份全流程报告 §3）
- 战斗观看：`GetBattleAsync(userMatch)` 拿战斗包 → BattleController 播放，三模式同一入口
- 放弃：`{mode}/abandon`，观看：`{mode}/watch`

### 1.3 状态机（服务器权威）
- `MatchState`: Queue(排队中) → Active(进行中) → Inactive(已结束)
- `ParticipationState`: Play(我的回合操作中) → Ready(已锁定阵容等战斗) → Watch(看战斗) → Done(对局结束) / Ghost(作为幽灵被别人挑战) / ScoreBattle(计分战)

---

## 2. Versus：随机匹配对战

### 2.1 匹配请求
```csharp
public class QueueVersusRequest : BaseRequest {
    RankedPlayers Players;  // Duel=0(1v1) / BattleRoyale=1(多人混战)
    RankedTime Time;        // RealTime=0(同步) / Async=1(异步回合制)
    bool Mirror;            // 镜像规则（双方阵容相同，纯拼运营）
}
public class ReadyVersusRequest : BaseRequest {
    Guid MatchId; Guid ParticipationId; int Turn;  // Turn 校验防过期提交
}
```
- 客户端入口：`ServiceWeb.QueueVersusAsync(QueueVersusRequest)` / `ReadyVersusAsync`
- 排队成功 → Hub 推送 `MatchChanged(UserMatchModel)` → 进入建船

### 2.2 对局全量状态 `VersusModel : ModeModel`（字段实证）
```csharp
int MaxPlayerCount / ActivePlayerCount / ReadyPlayerCount;
PackMode PackMode;              // Any=0 / Host=1（宠物包谁说了算）
RankedPlayers PlayerMode;       // Duel / BattleRoyale
int Lives; int TurnDuration;    // 回合时长（秒）
List<VersusPlayerModel> Players; // 全桌玩家
int CurrentTurn; Nullable<DateTime> EndTurnTime;
SpectatorMode SpectatorMode;    // None/Host/Players/All
VersusSettings Settings;        // 私房规则
LossPointsMode LossPointsMode; Nullable<int> LossPointsCap;
Nullable<bool> FreeCustom; bool PublicNext;
```
`VersusPlayerModel`（桌上每个玩家的公开状态）：
```csharp
Guid UserId / ParticipationId; Nullable<Guid> NextOpponentId; Nullable<bool> NextOpponentClone;
string DisplayName; Pack Pack; bool WildPack; int Rank;
string BoardAdjective / BoardNoun;   // 玩家船名
int Lives; List<MinionModel> Minions / Relics;  // ★所有人阵容互相可见
Nullable<BattleOutcome> Outcome; Nullable<bool> Kicked;
```
> 注意：Versus 模式下所有玩家的当前阵容（Minions/Relics）对全桌可见——这是设计使然，不是漏洞。

### 2.3 模式常量 `VersusConstants`（数值实证）
```csharp
LossPointsMode = 4 (SingleRegain); Lives = 10; LivesMax = 30; LivesMin = 1;
MinPlayers = 2; MaxPlayers = 16; ExtraMaxPlayers = 64;
TurnDurationMin = 30; TurnDurationMax = 259200;  // 30秒 ~ 3天
TurnDurationAsyncCutoff = 600;   // 回合 > 10分钟 = 异步模式
EndTurnGracePeriod = 3;          // 结束回合 3 秒宽限
NameLengthMax = 32;
```
- **同步/异步一体设计**：同一个 Mode，回合时长 ≤600s 走实时推送节奏；>600s（最长3天）走异步——双方各自在自己方便时 build/end，服务器在回合截止统一解析。Async 排队由 `RankedTime.Async` 指定。
- 异步对战天然对齐 Arena 的"离线也能玩"体验，等于把 PVP 做成了回合制邮局。

### 2.4 私房 Skirmish（Versus 的变体，同一套管线）
```csharp
// 端点：versus/create-skirmish → versus/join-skirmish → versus/start-skirmish
CreateSkirmishRequest { VersusSettings Settings; }
JoinSkirmishRequest   { string MatchName; }   // 用房名加入
StartSkirmishRequest  { string MatchName; }   // 仅房主可开（服务端校验，错误消息实证）
ChangeSkirmishRequest { string MatchName; Nullable<bool> Public; }
// 房主管理：versus/kick(KickUserRequest{ParticipationId})、versus/leave、versus/poke(戳挂机)
```
`VersusSettings`（私房全部可调项，字段实证）：
```csharp
string MatchName; int TurnDuration; PackMode PackMode; int Players; bool CustomRules;
SpectatorMode SpectatorMode;
Nullable<LossPointsMode> LifeMode; Nullable<int> LossCap; Nullable<int> Lives;
Nullable<int> ShopRewards;       // 商店奖励倍率
Nullable<bool> HardMode;         // 硬核模式
Nullable<bool> NextOpponent;     // 是否显示下一对手
Nullable<MinionEnum> WackyMinion; List<MinionEnum> WackyMinionParameter; bool Inverted;
                                 // Wacky 玩法：全场某宠物规则魔改
```
服务端校验错误消息实证（可直接当参数边界文档用）：
- "Versus match duration must be at least: {0} seconds." / "at most: {0}"
- "Versus match lives must be at least: {0}." / "at most: {0}"
- "Versus match can't be started with only 1 player." / "can't be started when public." / "can't be started by non-host."
- "Custom packs can't be played in ranked versus."（排位锁自定义包）

### 2.5 Versus 战斗流程时序
```
versus/queue(Players,Time,Mirror) ──→ Hub:MatchChanged ──→ 建船 Build
  → 每回合: build/start → 操作 → build/end
  → ReadyVersusRequest{MatchId,ParticipationId,Turn} 就绪
  → 全员就绪或超时(EndTurnTime+3s宽限) → 服务器解析战斗
  → Hub 推送 → versus/watch 或 GetBattleAsync → 看战斗
  → 败者 Lives--(LossPointsMode=4: 一败一命，RegainTurns 指定回合回血)
  → Lives=0 淘汰(Kicked/Outcome 回写 VersusPlayerModel)
  → 剩最后一人 → 结算：Elo(OldRank→NewRank, 基准1500) + HandleRankResponse
```

---

## 3. Arena：单机竞技场（爬塔连胜）

### 3.1 模式常量 `ArenaConstants`（数值实证）
```csharp
public const int Lives = 5;          // 5 命
public const int Victories = 10;     // 10 胜封顶通关
public const LossPointsMode LossMode = 4;  // SingleRegain：败场扣1命，特定回合回血
public static readonly List<int> RegainTurns;  // 回血回合表（cctor 初始化）
```
排队请求（带可选难度/诅咒/镜像）：
```csharp
public class QueueArenaRequest : BaseRequest {
    bool Mirror;                    // 镜像开局
    Nullable<Difficulty> Difficulty;// 难度
    Nullable<bool> Cursed;          // 诅咒模式（高难变体）
}
public class ReadyArenaRequest : BaseRequest { Guid ParticipationId; }  // 无 MatchId/Turn
```

### 3.2 对手来源：真人阵容快照（Ghost 机制，多重实证）
- `ParticipationState.Ghost = 4` —— 玩家参与过的对局阵容会作为"幽灵"留在服务器
- `GameConstants.GhostParticipationId` —— 全局幽灵占位 Id
- `ServiceWeb.GetGhostBoardDebug(Guid id)` / `GetGhostBoardDebug(Guid boardId, int turn)` —— 拉幽灵阵容板
- 端点实证：`debug/get-ghost-board?id={0}`、`debug/get-ghost-board-by-board-id?boardId={0}&turn={1}`
- 调试命令实证：`[Command("battle.db.ghost")] LoadDBGhost(playerId, opponentId, masterSeed)` —— 可用任意两个玩家Id+种子直接复现一场幽灵战
- `IsGhostsDisabled(BoardModel board)` —— 幽灵技能（宠物"Ghost"=MinionEnum 90）的禁用判定
- `UserMatchModel.OpponentId` 在 Arena 下装的就是幽灵 ParticipationId

**即：Arena 不是打 AI 生成的怪，而是打"其他真人玩家当年打到这一层时的阵容快照"。** 玩家每次打完 Versus/Arena 的阵容都成为幽灵池的一部分（ParticipationState.Ghost + history/fetch 链路），Arena 从中按难度抽人。这就是"单机玩法"却始终有真人味的原因。

### 3.3 Arena 战斗流程
```
arena/queue(Mirror,Difficulty,Cursed)
  → 服务器从幽灵池抽 NextOpponent（写入 UserMatchModel.OpponentId）
  → arena/ready(ParticipationId) → 建船（与 Versus 完全一致）
  → 回合循环：build/start → 操作 → build/end（无对手在线等待，无超时压力）
  → GetBattleAsync → 播战斗（对手板 = 幽灵快照板）
  → 胜：Victories++（TallyArena 奖杯动画）；败：Lives--，RegainTurns 回合回血
  → Victories=10 → 通关 Finale（TallyArenaFinale）；Lives=0 → 淘汰
  → 结算 TallyArenaModel：
      Mascot / Victories / VictoriesMax / Lives / LivesMax
      OldRank / NewRank（Rating，公式在 ArenaUtility.GetRatingPoints(victories,losses)）
      LossIncrementer / Outcome / MatchOutcome / Finale
      Enemies(List<MinionEnum>) / Board / SkipConfirm
  → 积分：ArenaUtility.GetVictoryPoints(victories) / GetVictoryPointsAddition / GetTier(turn)
     （积分表数值在 GetVictoryPointsList 机器码内，dump.cs 静态层不可见，需反汇编或实测）
```

### 3.4 结算 UI `TallyArena`（组件实证，复刻直接照抄）
- TrophyPrefab × Victories（奖杯逐个点亮）、HeartPrefab × Lives（心，SingleHeartCutoff 以下合并为单心+数字）
- StatusVictory/StatusDraw/StatusLoss + Finale 变体图
- Cursed 图标、Difficulty 图标、Minions 展示（战后我的阵容）
- 本地化键：GameWon/GameLost/GameAbandoned/BattleVictory/BattleDefeat/BattleDraw/Turn

---

## 4. BullyRush：霸主挑战（PvE 周更Boss）

### 4.1 模式常量 `BullyRushConstants`（数值实证）
```csharp
public const int Lives = 3;            // 3 命
public const int Turns = 14;           // 14 回合
public const int ChestTurn = 15;       // 第15回合=开宝箱（Bully Chest）
public const int WinMoustacheBonus = 5;// 每胜一场+5胡子分
public const LossPointsMode LossMode = 1;  // Single：一败扣一命（无回血）
public const int VictoriesMax = 14;
```

### 4.2 Boss 数据模型 `BullyRushModel : ModeModel`（字段实证）
```csharp
List<BullySetModel> Bullies;   // 全部 Boss 关卡
DateTimeOffset StartDate;      // 本期开始时间（周更）
BullyDifficulty Difficulty;    // 难度档
Nullable<int> Seed;            // ★战斗种子由模式下发
Nullable<int> ShopSeed;        // ★连商店刷新都是固定种子（全玩家同商店序列！）

public class BullySetModel {   // 单个 Boss 关卡
    string Name;               // Boss 名
    Guid LeaderboardId;        // 本关排行榜 Id
    int Turn;                  // 第几回合遇到
    string SerializedBoard;    // ★Boss阵容=服务端下发的短字符串
    Pack Pack; Nullable<Background> Background;
}
// 客户端解析：BoardParser.ParseBullyBoard(BullySetModel) → BoardModel
// 底层：ParseMinionString(shortString, uncappedStats) —— "20h/12a" 这类压缩字符串直接解析成宠物
// 关卡校验：BullyRushExtensions.GetBullyRushSet(model, turn) + EnsureFinalChestTurn()
```
- 七档难度 `BullyDifficulty`（命名趣味实证）：Paper → Tinfoil → BubbleWrap → CardBoard → DuctTape → ToyBrick → Seatbelt
- 排队：`ServiceWeb.QueueBullyRushAsync(BullyDifficulty)`，就绪 `ReadyBullyRushAsync`（与 Arena 同构：只带 ParticipationId）

### 4.3 BullyRush 战斗流程
```
bullyRush/queue(difficulty)
  → 服务器返回 BullyRushModel（本期全部 Boss 关卡+种子+难度）
  → 每回合 turn：GetBullyRushSet(model, turn) 取本关 Boss
      → ParseBullyBoard(SerializedBoard) 解析 Boss 阵容
      → 正常建船（ShopSeed 固定 → 所有玩家商店序列一致，纯拼运营）
      → build/end → 服务器用 BullySet.Turn+Seed 预解析 → 看战斗
  → 胜：Moustache++（每场+5 WinMoustacheBonus，结算 UI 有胡子计数动画 PlayBullyMoustacheCounter）
  → 败：Lives--（LossMode=1 无回血），3 败淘汰
  → Turn=14 全打完 → Turn15 ChestTurn 开宝箱（Bully Chest 奖励）
  → 排行榜：leaderboard/bully/{LeaderboardId}（每关独立榜，周榜）
  → 结算 HandleBullyRankResponse(UserBullyRankChanged)
```

### 4.4 设计亮点（对复刻最有价值）
1. **Boss 关卡=一段字符串**：`SerializedBoard` 压缩串走 `ParseMinionString`，一张 Boss 表就是一个 JSON 数组，策划零成本配关卡。
2. **ShopSeed 全局固定**：PvE 玩法把商店随机性也锁定，全玩家同一商店序列 → 完全公平的速度/运营竞赛，榜单才有意义。
3. **周更即换内容**：`StartDate` + 新一组 BullySet + 新 LeaderboardId = 新一期，无需发版。

---

## 5. 三模式差异收敛表（复刻时的模式层设计模板）

| 差异点 | 实现位置 | 复刻建议 |
|---|---|---|
| 对手来源 | 服务器：Versus=匹配 / Arena=幽灵池 / BullyRush=BullySet表 | 做成 `IOpponentProvider` 策略接口 |
| 生命/回合/扣血 | `XxxConstants` 静态常量类（Lives/Turns/LossMode/RegainTurns） | 模式配置对象，不写死在引擎 |
| 请求 DTO | 各模式独立 Queue/Ready/Abandon/Watch 四件套，Ready 参数逐渐简化 | 统一 BaseRequest + 模式子类 |
| 子模型 | UserMatchModel 挂三个 Nullable 子模型 | 组合优于继承，客户端按 Mode 取 |
| 结算 UI | TallyArena（奖杯/心/胡子）vs Versus 的 Rank 面板 | 共用结算骨架 + 模式插件段 |
| 排行榜 | ranked(全局Elo) / bully/{id}(周榜) / arena(Rating) | 榜单 Id 由模式自带 |

**一句话总结：一个战斗引擎 + 一个回合协议，三种玩法只是三个"对手供给器 + 三张常量表 + 三张结算皮"。这就是 SAP 能用极小代码量维护三玩法的原因，也是最值得复刻的架构决策。**

---

## 附：本次解包新增关键类 dump.cs 行号
```
UserMatchModel 419124 | UserMatchModelArena 419449 | UserMatchModelBullyRush 419461 | UserMatchModelVersus 419488
ArenaConstants 421061 | ArenaModel 421076 | ModeModel 421104 | VersusCheckModel 421128 | VersusConstants 421159
VersusModel 421177 | VersusPlayerModel 421243 | VersusSettings 421385 | BullyRushModel 421594 | BullySetModel 421643
ClientConfigModel 422546 | BattleBuilder 422620 | QueueArenaRequest 449980 | ReadyArenaRequest 450038
QueueBullyRushRequest 450975 | ReadyBullyRushRequest 451008 | ChangeSkirmishRequest 453258 | CreateSkirmishRequest 453296
JoinSkirmishRequest 453368 | QueueVersusRequest 453589 | ReadyVersusRequest 453650 | StartSkirmishRequest 453729
GhostParticipationId 454417 (GameConstants) | ArenaUtility(Core) 411487 | ArenaUtility(Scripts) 467522
BullyRushExtensions 458913 | ServiceWeb(Arena/BullyRush方法区) 491558-491680 | TallyArenaModel 492750 | TallyArena 492867
```
