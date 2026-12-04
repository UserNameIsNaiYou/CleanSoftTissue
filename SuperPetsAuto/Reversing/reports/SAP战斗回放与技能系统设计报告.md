# SAP 战斗回放与技能系统设计报告
## （下载数据 → 回放的完整链路 + 技能装配架构）

> 数据来源：dump.cs 实证（含行号索引），承接《对局全流程架构报告》《三玩法解包报告》

---

## 1. 回放是两层架构：单战回放 + 整局回放

SAP 的"回放"不是一个功能，是两个：

| 层 | 数据来源 | 消费者 | 实现 |
|---|---|---|---|
| **战斗回放**（一场战斗的逐事件播放） | `BattleModel`（服务端预解析下发） | 观战界面、PlaybackControls 的 8 个按钮 | `BoardResolver` 确定性重演 |
| **整局回放**（从进局到结束的每一步操作） | `PlaybackModel`（服务端录制的动作流） | Replay 页面、分享回放 | `PlaybackManager` 逐动作重演 |

关键认知：**客户端从来不"录制"任何东西**。两层回放的数据都是服务端打包下发的——战斗包本来就是确定性的，动作流本来就是服务端的请求日志。回放是这个架构的免费副产品。

---

## 2. 第一层：单战回放（下发的数据怎么变成一场能看的战斗）

### 2.1 服务端下发什么

`BattleModel`（dump.cs 415051 行，字段全量）：
```csharp
public class BattleModel {
    Guid Id;
    int Seed;                        // ★ masterSeed：整场战斗唯一的随机源
    BattleOutcome Outcome;           // 胜/负/平（服务端已算好，回放只是"验证"）
    DateTimeOffset ResolvedOn;       // 服务端解析时间
    BattleUserModel User;            // 我方元信息（名字/头像）
    BoardModel UserBoard;            // ★ 我方开战阵容快照
    BattleUserModel Opponent;
    BoardModel OpponentBoard;        // ★ 敌方开战阵容快照
    BoardModel ResultingBoard;       // ★ 战后双方阵容（含存活的永久成长）
    int EndResult;                   // 伤害结算值（扣几命）
}
```

网络包总大小：双方阵容（每只宠物就是一个短字符串如 `20h/12a`）+ 一个 int 种子。**一场战斗的全部信息 < 2KB。**

### 2.2 客户端怎么播：确定性重演

`BoardResolver`（454963 行）是唯一入口：
```csharp
public BattleState Run(BoardModel playerBoard, BoardModel opponentBoard,
                        int masterSeed, BattleUserModel player,
                        BattleUserModel opponent, bool MirrorOpponentShip)
{
    int playerSeed   = CalculateUserSeed(player.Id,   masterSeed);  // ★ 双方各派生一个种子
    int opponentSeed = CalculateUserSeed(opponent.Id, masterSeed);
    return RunBattle(merge(player, opponent), masterSeed, playerSeed, opponentSeed);
}
```

`RunBattle` 内部：`ProcessBattle()` 是 `IEnumerable<BattleState>` 迭代器——**每执行一个事件，产出一个 BattleState 快照**：
```csharp
public class BattleState {          // 416579 行：战斗时间线上的"一帧"
    int Seed; int PlayerSeed; int OpponentSeed;
    int Turn; int CurrentEventIndex;
    BoardModel BoardModel;          // 此刻全场状态
    IBoardEvent LastEvent;          // 刚发生的事件
    IBoardEvent NextEvent;          // 下一个事件
    BattleOutcome Outcome;          // 当前战局判断
    Owner CurrentPriority;          // 当前行动方（左右轮流）
    int DamageDealt/DamageTaken/HealthGiven/PetsDefeated/EnemiesKnockedOut;
    List<IBoardEvent> EventLog;     // 完整事件日志
    int EventDepth;                 // 事件嵌套深度（能力触发能力）
}
```

**这就是回放能"任意回退/快进"的秘密**：BattleState 序列是纯函数的输出，`PlaybackControls` 的 Rewind/Skip/Goto 只是移动 `CurrentEventIndex` 指针并重新渲染对应快照，不需要任何undo逻辑。

### 2.3 防作弊对账
`CalculateBattleSystemsHash(out int endRoll)`——客户端重演完后把随机数消耗序列算哈希，与服务端比对。种子派生公式 `CalculateUserSeed(userId, masterSeed)` 在客户端和服务端是同一份代码（Spacewood.Core 无 Unity 依赖，服务器直接引用同一个 DLL 源码）。

### 2.4 WatchBattle 的结算包
`WatchModel`（420769 行）：战斗播完后 UI 展示的结算数据：
```csharp
public class WatchModel {
    MatchOutcome Outcome;
    Nullable<int> PointsGained; Nullable<int> PlayerPoints;
    List<int> MatchPoints;                      // 多人模式的每人积分
    Dictionary<QuestEnum, int> QuestPoints;     // 任务进度
    Nullable<int> PremiumPoints;
    UserRankChanged NewRank;                    // Versus Elo 变化
    UserBullyRankChanged NewBullyRank;          // BullyRush 胡子分变化
}
```

---

## 3. 第二层：整局回放（PlaybackManager + 动作流）

### 3.1 录制格式 `PlaybackModel`（409268 行）
```csharp
public class PlaybackModel {
    Guid UserId / ParticipationId / MatchId;
    string UserName; DateTimeOffset CreatedOn;
    Mode Mode; Nullable<MatchOutcome> Outcome; Nullable<int> LastTurn;
    BuildModel GenesisBuildModel;        // ★ 开局初始状态（商店第一页+初始金币）
    string GenesisModeModel;             // 模式数据（Arena难度/BullyRush关卡表）
    List<PlaybackModelAction> Actions;   // ★ 全部动作按时间序
}
public class PlaybackModelAction {       // 409426 行：单个动作
    PlaybackEnum Type;                   // 动作类型（见下）
    int Turn;                            // 第几回合
    string Request;                      // ★ 发给服务器的请求原文（JSON）
    string Response;                     // ★ 服务器响应原文（全新 BoardModel）
    string Build;                        // 该动作后的棋盘快照
    string Battle;                       // 若触发战斗，战斗包引用
    string Mode;                         // 模式数据快照
    DateTimeOffset CreatedOn;
    int BuildChangeCount;
}
```

`PlaybackEnum`（448419 行）——动作类型全集 14 种：
```csharp
GameReady=0, GameMode=1, GameWatch=2, GameAbandon=3,
PlayerActionStartTurn=4, PlayerActionRollShop=5, PlayerActionPlayMinion=6,
PlayerActionStackMinion=7, PlayerActioPlaySpell=8, PlayerActionSellMinion=9,
PlayerActionChoose=10, PlayerActionEndTurn=11, PlayerActionNameBoard=12,
PlayerActionCommitBoard=13
```

### 3.2 播放引擎 `PlaybackManager`（487968 行，MonoSingleton）
核心字段与方法（方法名即逻辑）：
```csharp
PlaybackModel Model; int Index;          // 当前播放到的动作下标
UserMatchModel OldUserMatch;             // 备份玩家当前真实对局状态
bool WaitForBattle;                      // 播到战斗时暂停等播完
BuildMain Build; BattleController Battle;// 复用真实的建船/战斗 UI
BoardResolver Resolver;                  // ★ 本地战斗解析器（同第一层）

StartPlaybackByTurn(model, turn)  / StartPlaybackByIndex(model, index)
PlaybackFirstAsync / PlaybackContinueAsync      // 主循环：逐动作推进
PlaybackAction(action)                          // 执行单个动作
LoadBuildAsync / LoadBattleAsync / WatchBattle  // 场景切换（建船↔战斗）
BuildModel ResolveAction(BuildModel buildModel, PlaybackModelAction action)
                                                // ★ 本地重演回合动作
Validate(model)                                 // 回放前校验完整性
```

### 3.3 整局回放的推进逻辑（伪代码，从方法签名实证还原）
```
从 Actions[0] 开始循环：
  switch (action.Type):
    GameMode     → 用 action.Mode 恢复模式上下文（Arena/BullyRush 数据）
    GameReady    → 加载 GenesisBuildModel 作为初始棋盘
    StartTurn    → 本地跑 StartTurn 逻辑（发金币/升级商店/触发回合开始技能）
    RollShop / PlayMinion / StackMinion / PlaySpell / Sell / Choose
                 → ResolveAction() 本地应用动作到棋盘（不联网！）
    EndTurn      → 准备战斗
    GameWatch    → action.Battle 拿战斗包 → 第一层回放（WaitForBattle=true 等播完）
    GameAbandon  → 结束
  Index++，PlaybackTimeline 渲染回合刻度，随时可 Goto 任意回合
```
**动作的"结果"不是重算的，而是直接读 `action.Response`（服务器当年的原始响应）**；`ResolveAction` 本地重演主要用于快进到中间状态时补齐棋盘，以及校验对账。

### 3.4 回放数据从哪来
服务端端点（strings.txt 实证）：
- `playback/fetch`（`FetchPlaybackRequest{MatchId, ParticipationId}`）
- `playback/fetch-by-history`（`FetchPlaybackByHistoryRequest`，从历史列表取）
- `ReplayModel` / `Replay` 页面 / `ReplayItem` 列表项——游戏内"回放历史"入口
- `PlaybackManager.HandleShare` → LocalizedStringReplayCopied——回放可复制分享

---

## 4. 技能系统设计（重点：Ability 的装配架构）

### 4.1 总装配图

```
Ability（一只宠物的技能）
 ├─ Enum: AbilityEnum              ← 技能 ID（976 个）
 ├─ Level: int                     ← Lv1/2/3 数值缩放
 ├─ Trigger: TriggerBase           ← "什么时候触发"（234 种 TriggerEnum）
 │    └─ List<ConditionBase>       ← "触发条件是否满足"（37 种 ConditionEnum）
 ├─ List<AbilityPair> Pairs        ← "对谁做什么"，每对：
 │    ├─ Targets: TargetsBase      ← 目标选择器（21 种）
 │    └─ Effect: EffectBase        ← 效果（60+ 种 Effect 类）
 ├─ Aim: TargetsBase               ← 施法指向（给玩家选目标的技能用）
 ├─ Aura 系列字段                  ← 光环（范围/方向/阵营/Tier过滤）
 ├─ Repeat / TriggerLimit / Charges ← 触发次数/充能控制
 ├─ Power / PowerGoal              ← 能量条技能（攒满了爆发）
 └─ About/FinePrint/Hidden*        ← 描述文案与渲染开关（约20个bool）
```

一个技能 = **Trigger（时机）× Condition（条件）× Targets（对象）× Effect（行为）** 的四元组声明，外加 Aura 光环系统和元数据。策划配置这些字段，不需要写代码。

### 4.2 Trigger：234 种触发时机（449497 行起，全量枚举）
设计模式值得注意——**同一个基础事件派生多个"计数变体"**，而不是用参数：
```
SpendGold=60, SpendGold2=61, SpendGold3=62, ..., SpendGold15=231   （花第N笔金币）
Roll2=69, Roll3=70, ..., Roll100=232                                （第N次刷新）
FriendSold2=91, FriendSold3=92, ..., FriendSold5=94                 （卖第N只）
Eat2=173, Eat3=174, ..., Eat5=176                                   （吃第N口）
EnemyHurt5=158, EnemyHurt10=151, EnemyHurt20=152                    （敌人受伤N次）
```
这是为了**技能描述本地化**：每种 TriggerEnum 在文案表里对应一句完整人话（"每当你花掉第3枚金币时…"），策划不用拼模板字符串。代价是枚举膨胀，收益是描述系统零逻辑。
另有 `TriggerComposite`（组合触发器）处理"或"关系（如 `CompositeBuyOrStartTurn`、`ThisHurtOrFaint`）。

`TriggerBase` 契约（431886 行）：
```csharp
public abstract class TriggerBase {
    TriggerEnum Enum; List<ConditionBase> Conditions; bool Hidden; bool Invert; int? TypeLimit;
    public TriggerResult IsTriggered(TriggerArgs args)   // 模板方法：先查 Conditions 再调抽象方法
    protected abstract bool IsTriggeredRaw(TriggerArgs args);
}
public abstract class TriggerBaseMinion<T> : TriggerBase {  // 作用于"某只宠物"的触发器
    Type TriggerEventType;             // 泛型绑定具体 TriggerEvent 类型
    MinionFinder MinionFinder;         // 找到"这只宠物"是谁
}
```

### 4.3 Condition：37 种触发条件（444467 行）
`ConditionBase.Check(ConditionArgs)` → bool，支持 `Invert()`（取反）、`Fumble`（视觉打滑）、`TrueWhenSilly`（Silly 模式豁免）。典型条件：`HasGold / Has2Gold / IsTurnOdd / IsTurnEven / MoreEnemies / HasLevel3Friend / IsStartOfBattle / WasPreviousOutcomeLost`（看上一场战斗结果！——输了一场才触发的宠物）。

### 4.4 Targets：21 种目标选择器（441028 行起）
```csharp
public abstract class TargetsBase {
    protected abstract List<ItemId> GetTargetsRaw(TargetsArgs args);
}
```
实现类清单：`TargetsAbsolute`（绝对位置+阵营+偏移）、`TargetsAim`（玩家指向）、`TargetsCondition`（**条件三目**：满足条件选TrueTargets否则FalseTargets）、`TargetsExcept`（排除法）、`TargetsFind`（搜索匹配）、`TargetsEmpty`（空位）、`TargetsInvert`、`TargetsLastSummoned`、`TargetsMiddle`、`TargetsMirror`（镜像位）、`TargetsNotAim`、`TargetsRelative`（相对位置）、`TargetsReversed`、`TargetsScan`（扫描）、`TargetsSelf`、`TargetsSilly`、`TargetsTriggerCause/Source/Target`（**触发因果链**：谁引发的事件/事件源/事件目标）、`TargetsUntil`。

### 4.5 Effect：60+ 种效果，核心是"只产事件，不改状态"
`EffectBase` 契约（430627 行）：
```csharp
public abstract class EffectBase {
    public EffectResult ActivateGlobal(EffectGlobalArgs args);
    public EffectResult ActivateSingle(EffectSingleArgs args);   // 每目标调一次
    protected virtual EffectResult OnGlobal(...);   // 子类二选一实现
    protected virtual EffectResult OnSingle(...);
}
public class EffectResult {
    public List<IBoardEvent> Events;   // ★ 效果的输出 = 一组棋盘事件
    public EffectBase Effect;
}
```
`EffectGlobalArgs`（一次激活的上下文）：`Board / Owner / Level / TargetIds / SourceId / TriggerEvent / BoardEvents(输出队列) / IRandom Random / EffectMultiplier / Reversed / Spell`。

**效果清单抽样**（完整 60+ 见 437275-440169 行）：伤害类 `EffectDamage / EffectDestroyMinion / EffectJumpAttack`；增益类 `EffectGiveBuff / EffectGiveExp / EffectSetStats / EffectSwapStats / EffectShuffleStats`；召唤类 `EffectSummon / EffectSummonGlobal / EffectSummonRetriever / EffectResurrect / EffectTransform`；经济类 `EffectGainGold / EffectGainLives / EffectGainRolls / EffectGainTrumpets / EffectDiscountMinion / EffectSetPrice`；商店类 `EffectAddShopMinion / EffectAddShopSpell / EffectBuffShopPermanent / EffectFreezeShop / EffectReplaceMinionShop / EffectSwallowShop`；控制流类 `EffectComposite / EffectCondition / EffectRandom / EffectRepeat / EffectRepeatTrigger / EffectPlaySpell / EffectForceActivateAbility / EffectStealMinion / EffectStealPerk / EffectStealSpell / EffectGiveAbility / EffectCopyAbility / EffectCopyStats / EffectRememberMinion`（记忆类技能）。
召唤物二次加工：`EffectSummonProcessor` 10 种（CopyAttack/CopyHealth/CopyLevel/SetAttack/MakeEnemy...）。

### 4.6 一个完整例子（从装配结构反推）
"臭鼬 Skunk（EnemySummoned 时对最后一只敌人施加Debuff）"大致等价于：
```csharp
new Ability {
    Enum = AbilityEnum.SkunkAbility,
    Trigger = new TriggerEnemySummoned {     // TriggerEnum.EnemySummoned=12
        Conditions = { new ConditionIsBattle() }
    },
    Pairs = {
        new AbilityPair(
            targets: new TargetsTriggerTarget(),          // 引发事件的那只敌人
            effect:  new EffectGiveDebuff { ... }         // 产出 DebuffMinion 事件
        )
    },
    About = "Start of battle: Reduce the highest Health enemy by {0}% Health",
    // Lv1/2/3 的百分比数值在 AbilityConstants 工厂里按 Level 查表
}
```
（说明：具体某只宠物的工厂代码在 `AbilityConstants` 的 cctor 中，IL2CPP 静态层只保留签名；但装配 Schema 是上面这样从 Ability/AbilityPair/TriggerBase/EffectBase 的字段结构实证的。）

### 4.7 事件 → Mutator：效果如何真正改变棋盘
Effect 产出的 `IBoardEvent` 由 **98 个 BoardMutator** 消费（457102-458739 行，全量清单在 dump.cs）：
```csharp
public abstract class BoardMutator<T> : BoardMutator   // T = 监听的事件类型
// 例：
PlayMinionMutator   : BoardMutator<PlayMinion>          // 上宠物
RollShopMutator     : BoardMutator<Do<RollShop>>        // 刷新商店
SellMinionMutator   : BoardMutator<Try<SellMinion>>     // 卖宠物
SummonMinionMutator : BoardMutator<Do<SummonMinion>>    // 召唤
DamageAttemptMutator: BoardMutator<Try<DamageMinion>>   // 伤害尝试
GiveMinionBuffMutator : BoardMutator<Try<BuffMinion>>   // 加Buff
TransformMinionMutator: BoardMutator<Try<TransformMinion>>
SetBattleStateMutator.StartBattle/Trade/Move/Cleanup   // 阶段状态机
```
`Try<T>` 前缀 = 可能被拦截（免疫/护盾/禁止），`Do<T>` = 无条件执行，`Done<T>`/`Phase*` = 收尾与阶段标记。**事件流 + 有序 Mutator 管道 = 战斗/商店的全部状态变更**，与 ECS 思想同构，但按"事件类型→处理器"组织而非"组件→系统"。

---

## 5. 对复刻的核心建议（回放+技能）

1. **战斗包 = 阵容 + 种子 + 结果**，客户端重演。天然获得：回放、观战、断线重连、防作弊哈希、0 帧同步带宽。前提是战斗逻辑必须是纯函数（无时钟、无外部输入）。
2. **整局录制存的是"请求响应原文"**（`PlaybackModelAction.Request/Response`），不是事件流。体积小、可审计、可做对局分析（`debug/battle-from-analytics` 端点证明他们自己就这么用）。
3. **技能用四元组声明**：Trigger×Condition×Targets×Effect，光 spells/pets/relics/tribes 就覆盖了 976 个技能 ID。计数变体枚举（SpendGold2/3/.../15）保证每条技能描述都是完整人话。
4. **Effect 只产事件不摸状态**：状态变更全部收口到 Mutator 管道，换来确定性（同输入必同输出）和可回放性。这是整个架构的第一因。

---

## 附：行号索引
```
BattleModel 415051 | BattleState 416579 | WatchModel 420769
PlaybackModel 409268 | PlaybackModelAction 409426 | PlaybackEnum 448419
PlaybackManager 487968 | PlaybackControls 487488 | PlaybackTimeline 488232 | Replay页面 484899
FetchPlaybackRequest 451684 | FetchPlaybackByHistoryRequest 451656
BoardResolver 454963 | CalculateUserSeed/CalculateBattleSystemsHash 同类内
Ability 423226 | AbilityPair 429419 | AbilityActivation 424390 | AbilityCollection 424403
AbilityEnum 428351(976项) | TriggerEnum 449497(234项) | ConditionEnum 444467(37项)
TriggerBase 431886 | ConditionBase 429485 | TargetsBase系 441028-442860(21种)
EffectBase 430627 | EffectGlobalArgs 430656 | EffectSingleArgs 430709 | EffectResult 430696
Effects 437275-440169(60+种) | BoardMutator<T> 461903 | 全部Mutator 457102-458739(98种)
```
