# Plan：CleanSoftTissue 轻联网三玩法与服务端战报演出架构蓝图

> 记录时间：2026-12-04。读者：人 + AI。状态：生效。
> 决策依据：`AGENTS.md`、`ADR_0001`、`ADR_0008`、`Docs/GLOSSARY.md`、`Docs/SuperPetsAuto/Reversing/reports/`。

---

## 1. 目标与玩法总览

将项目从单机实时战斗原型升级为**轻联网 + 2D + 策略 + 玩家对战**完整框架：全项目统一收口为**唯一Go权威服务端（算账本、算商店、算战斗）+ 唯一UE客户端演出与交互壳（播战报、做UI）**。

| 玩法入口 | Scenario标签 | 对手来源 | 核心规则 | 回合倒计时 |
| --- | --- | --- | --- | --- |
| **单机游玩** | `Scenario.Match`（`Mode=solo`） | 服务端预设AI/Boss阶梯关卡表 | 5心10胜通关，失败扣1心 | 无 |
| **随机匹配** | `Scenario.Match`（`Mode=match`） | **异步真人幽灵池**（同回合/同胜场真人历史阵容快照，池空AI兜底） | 5心10胜通关，0秒秒匹，记录胜率与积分 | 无 |
| **双人对战** | `Scenario.Match`（`Mode=duo`） | 房间码匹配到的真实好友（1v1实时同桌） | 默认6心，先掉完心者负；支持断线重连与认输 | **有（默认60秒 + 3秒宽限）** |
| **演武测试** | `Scenario.BattleTest` | 自由选定任意角色/怪物/灵宠/招式/秘术 | 无经济与生命限制，发`POST /api/debug/simulate`拿同格式战报演出 | 无 |

---

## 2. 减法清单（彻底退役冗余单机演算资产）

遵循最小复杂度原则，进入M1验证通过后，按以下清单彻底清理客户端实时GAS战斗结算代码，不留双轨死代码：

| 类别 | 待退役/替换文件 | 处置方式 |
| --- | --- | --- |
| 战斗GA（5个+基类） | `Gameplay/Battle/Abilities/CleanSoftTissueBattle*GA.{h,cpp}`、`Framework/AbilitySystem/CleanSoftTissueBattleGA.{h,cpp}` | **退役删除**（客户端不再执行技能逻辑） |
| 战斗GE/Exec/动态属性集 | `CleanSoftTissueBattleDamageExec`、`BattleDamageGE`、`BattleHealShieldGE`、`BattleBuffStatGE`、`BattleAttributeSet` | **退役删除**（血/盾/能/Buff状态改由战报播放器持有） |
| 实时战斗规则库 | `CleanSoftTissueBattleHelper.{h,cpp}`（实时掷骰子与GAS结算部分） | **退役删除**（核心公式完整迁移至Go服务端`Server/internal/battle/`） |
| 客户端Lua技能钩子 | `Lua/gameplay/battle/skills/dispatcher.lua`、`hero_zhanxian_ult.lua` | **退役删除**（斩仙剑诀已损生命增伤收口为服务端通用原子缩放规则） |
| 旧流程与战斗组件 | `CleanSoftTissueBattleFlowComponent`（实时队列部分）、`CleanSoftTissueBattleComponent`（GAS授技与回合GE部分） | **重构拆分**为纯舞台组件`BattleStageComponent` + 纯战报播放器`BattlePlaybackComponent` |

**明确保留并复用的既有优质资产**：
- `Base/Core/`：`ACleanSoftTissueGameMode`、`ACleanSoftTissuePlayerController`、`ACleanSoftTissueUnit`及其子类、`UCleanSoftTissueUnitVisualComponent`（Spine2D唯一边界）、`UCleanSoftTissueSpineRegistryAsset`。
- `Base/Support/`：`UCleanSoftTissueScenarioSubsystem`、`UCleanSoftTissueUISubsystem`、日志（`print`/`print_dev`）、GM与通用函数库。
- `Gameplay/Battle/Framework/Visual/`：`ACleanSoftTissueBattleEffectActor`（挂点/弹道/全屏Spine特效直接给战报播放器驱动）。
- `Game/Config/Csv/`：既有5张CSV配置源与Spine资源。

---

## 3. 全局架构与核心时序

### 3.1 分层拓扑图

```mermaid
flowchart TD
    subgraph CFG["单一配置真源 (Game/Config/Csv/)"]
        CSV["DT_Character / DT_Pet / DT_Trick / DT_Occultism / DT_BattleEffect<br/>+ DT_Pill / DT_ShopRule / DT_SoloStage"]
    end

    subgraph SRV["Go轻服务端 (Server/)"]
        API["HTTP REST API + WebSocket Hub"]
        AUTH["Auth模块 (Guest + 预留Steam Ticket -> JWT)"]
        MATCH["Match与Room管理 (Solo / Match幽灵池 / Duo实时倒计时)"]
        SHOP["Shop/Build管道 (10金/免费刷/冻结/买/卖/升星)"]
        SIM["BattleSimulator (纯确定性演算 -> FBattleReplayPacket)"]
        DB[("SQLite单文件数据库")]

        API --> AUTH
        API --> MATCH
        API --> SHOP
        MATCH --> SIM
        MATCH --> DB
        AUTH --> DB
        SHOP --> DB
    end

    subgraph UE["UE5客户端 (Game/)"]
        NET["Base/Support/Network<br/>UCleanSoftTissueNetworkSubsystem (HTTP + WebSockets)"]
        MSUB["Gameplay/Match<br/>UCleanSoftTissueMatchSubsystem (跨Scenario持久会话)"]
        SCEN["Scenario层<br/>Lobby / Match / BattleTest"]
        PLAY["BattlePlaybackComponent (消费FBattleReplayPacket + 倍速/暂停/Skip)"]
        STAGE["BattleStageComponent (正交相机/水墨背景/单位站位/特效)"]
        VIS["UCleanSoftTissueUnitVisualComponent (Spine2D动作与show帧)"]
        LUA["Lua UI层 (大厅/房间/商店备战/战斗HUD/结算)"]

        NET <-->|"HTTP + WS JSON"| API
        MSUB --> NET
        SCEN --> MSUB
        SCEN --> PLAY
        PLAY --> STAGE
        STAGE --> VIS
        LUA --> MSUB
        LUA --> PLAY
    end

    CSV -->|"启动直读"| SRV
    CSV -->|"导入DataTable"| UE
```

### 3.2 单回合商店与战斗演出时序（通用三玩法）

```mermaid
sequenceDiagram
    participant UI as Lua UI（商店/战斗HUD）
    participant MS as MatchSubsystem（UE）
    participant SRV as Go服务端
    participant PB as BattlePlaybackComponent（UE）

    UI->>MS: 点击刷新/冻结/购买/卖出
    MS->>SRV: POST /api/build/{roll|freeze|buy|sell} (带MatchId+Version+RequestId)
    Note right of SRV: 校验Version与金币→执行规则→更新SQLite
    SRV-->>MS: 返回最新BuildModel + Version
    MS-->>UI: 广播OnBuildUpdated刷新界面

    UI->>MS: 点击“锁定出战 / 结束回合”
    MS->>SRV: POST /api/build/end_turn
    alt Solo / RandomMatch（异步即时）
        Note right of SRV: 抽AI关卡或同回合真人幽灵→入库本回合幽灵快照<br/>0.001秒跑BattleSimulator生成战报→更新心数/胜场
        SRV-->>MS: 直接返回BattleReady + BattleId
    else DuoDuel（双人实时）
        Note right of SRV: 标记己方Ready；若对方未Ready则等待（超时+3s强制锁）
        SRV-->>MS: 返回WaitingOpponent
        SRV-->>MS: WebSocket推送 MatchChanged(State=Watch, BattleId)
    end

    MS->>SRV: GET /api/battle/{BattleId}
    SRV-->>MS: 下发FBattleReplayPacket（快照+步骤流+权威结果）
    MS->>PB: PlayReplay(Packet)
    loop 逐条消费FBattleReplayStep
        PB->>PB: 播Spine动作→等待show帧→按Step数值刷新血/盾/能/飘字/特效
    end
    PB-->>UI: 播完（或用户点Skip）→展示回合奖杯/扣心结算
    UI->>MS: 点击“下一回合”
    MS->>SRV: POST /api/match/watch_done
    SRV-->>MS: 返回下回合新BuildModel（或终局MatchResult）
```

---

## 4. 仓库目录规划

### 4.1 服务端目录（仓库根新增`Server/`）

```text
Server/
├── go.mod / go.sum
├── cmd/server/main.go               ← 启动入口（加载CSV、初始化SQLite、监听HTTP+WS）
├── internal/
│   ├── config/                      ← 直读Game/Config/Csv/全量配置与合法性校验
│   ├── store/                       ← SQLite连接、建表迁移与CRUD仓储层
│   ├── auth/                        ← 游客登录、JWT签发校验、Steam校验接口预留
│   ├── battle/                      ← 权威战斗模拟器（速度队列/六维六抗/原子效果/事件流产出）
│   ├── shop/                        ← 统一ShopTier(1~5)商店出货、冻结、买卖、同名升星(Lv1~3)
│   ├── match/                       ← 三模式状态机、AI关卡供给、幽灵池读写、双人房间与倒计时调度
│   └── api/                         ← HTTP路由、幂等中间件、WebSocket Hub推送
└── scripts/
    └── run_local.bat                ← 本机一键启动开发服务端（默认127.0.0.1:18080）
```

### 4.2 客户端UE模块增量目录（`Game/Source/CleanSoftTissue/`）

```text
Public/ & Private/
├── Base/Support/Network/
│   ├── CleanSoftTissueNetworkTypes.h         ← HTTP/WS通用配置、错误码、状态枚举
│   └── CleanSoftTissueNetworkSubsystem.{h,cpp} ← GameInstanceSubsystem：HTTP封装+JWT+WS重连
├── Gameplay/Match/
│   ├── CleanSoftTissueMatchTypes.h           ← FMatchModel、FBuildModel、FRoomInfo、FShopSlot
│   ├── CleanSoftTissueMatchSubsystem.{h,cpp} ← 跨Scenario持久对局会话、倒计时与事件总线
│   └── CleanSoftTissueScenarioMatch.{h,cpp}  ← 正式三玩法统一场景容器
├── Gameplay/Lobby/
│   └── CleanSoftTissueScenarioLobby.{h,cpp}  ← 主大厅场景（取代原ScenarioDefault作为主入口）
└── Gameplay/Battle/
    ├── CleanSoftTissueBattleReplayTypes.h    ← FBattleReplayPacket、FBattleReplayStep、快照结构
    ├── CleanSoftTissueBattleStageComponent.{h,cpp}    ← 2D正交相机、水墨背景、单位生成与站位
    ├── CleanSoftTissueBattlePlaybackComponent.{h,cpp} ← 纯战报演出播放器（1x/2x/3x/暂停/Skip）
    └── CleanSoftTissueScenarioBattleTest.{h,cpp}      ← 演武测试入口（调simulate端点+复用播放器）
```

---

## 5. 核心数据模型与接口契约

### 5.1 商店与构筑V1规则（已定稿）

- **商店等级（`ShopTier`）**：统一为`1~5`级，按回合自动升级：`ShopTier = min(5, 1 + floor((Turn - 1) / 2))`（即第1/3/5/7/9回合分别解锁1/2/3/4/5级商店）。
- **四类商品统一挂`ShopTier`**：不做各品类独立升阶，每条灵宠、招式、秘术、丹药只在CSV配置所属`ShopTier`（代表品质档位与解锁商店等级），商店等级越高，按权重表刷出高`ShopTier`商品概率越高。
- **回合经济**：每回合开始重置金币为`10`，并给`1`次免费刷新；之后每次刷新耗`1`金币；商店固定`5`格，任意格可免费切换冻结状态（跨回合保留）。
- **槽位、买卖与升星**：
  - 灵宠（`3`金，固定`1`槽）：买同名自动升星（`Lv1→Lv2→Lv3`），满星不再溢出；买不同名自动替换旧宠并返还旧宠星级对应金币（如`Lv`金币）；支持手动卖出。
  - 主动招式（`3`金，固定`1`槽）：同名升星（`Lv1→Lv3`），换招返还旧招星级金币。
  - 被动秘术（`3`金，**上限`6`槽**）：买同名自动升星（`Lv1→Lv3`）；若已满6槽且买新秘术，需先卖掉1门旧秘术腾出空位（卖出返还星级金币）。
  - 丹药（`2`金，无槽位占用）：即买即生效，永久增加主角本局基础属性（攻/防/血/速或六维，数值按丹药对应`ShopTier`配表）。
- **星级成长（V1统一口径）**：`Lv1 = 100%`基础数值/倍率，`Lv2 = 150%`，`Lv3 = 220%`（具体系数统一由商店规则表配置，严禁写死在代码里）。

### 5.2 HTTP REST API与WebSocket事件清单

所有业务端点统一使用JSON，除登录外请求头均携带`Authorization: Bearer <JWT>`，写操作均带`request_id`保证网络重试幂等。

| 分组 | 方法与路径 | 用途 | 核心请求/响应字段 |
| --- | --- | --- | --- |
| 鉴权 | `POST /api/auth/guest` | 一键游客登录/续登 | 请求：`device_id, display_name?`；响应：`user_id, display_name, token, active_match_id?` |
| 鉴权 | `POST /api/auth/steam` | Steam登录（M5启用） | 请求：`steam_ticket`；响应：同上统一结构 |
| 鉴权 | `POST /api/user/profile` | 修改昵称 | 请求：`display_name`；响应：`user` |
| 匹配 | `POST /api/match/start` | 开启单机或随机匹配对局 | 请求：`mode ("solo"\|"match")`；响应：`MatchModel + BuildModel` |
| 双人房 | `POST /api/room/create` | 创建双人房间 | 请求：`max_lives(默认6), turn_duration_sec(默认60)`；响应：`room_code, RoomModel` |
| 双人房 | `POST /api/room/join` | 输入房间码加入 | 请求：`room_code`；响应：`RoomModel` |
| 双人房 | `POST /api/room/start` | 房主开始双人对局 | 请求：`room_code`；响应：`MatchModel + BuildModel` |
| 双人房 | `POST /api/room/leave` | 离开未开局房间 | 请求：`room_code` |
| 备战 | `GET /api/match/{id}` | 拉取对局全量状态（重连/兜底） | 响应：`MatchModel + BuildModel` |
| 备战 | `POST /api/build/roll` | 刷新商店 | 请求：`match_id, version, request_id`；响应：`BuildModel, version` |
| 备战 | `POST /api/build/freeze` | 冻结/解冻商店槽位 | 请求：`match_id, version, slot_index`；响应：`BuildModel, version` |
| 备战 | `POST /api/build/buy` | 购买商品（含自动升星） | 请求：`match_id, version, slot_index, request_id`；响应：`BuildModel, version` |
| 备战 | `POST /api/build/sell` | 卖出灵宠/招式/秘术 | 请求：`match_id, version, item_kind, item_tag, request_id`；响应：`BuildModel, version` |
| 备战 | `POST /api/build/end_turn` | 锁定阵容，触发战斗或等待对手 | 请求：`match_id, version, request_id`；响应：`state ("watch"\|"waiting"), battle_id?` |
| 战斗 | `GET /api/battle/{battle_id}` | 下载权威战报剧本 | 响应：`FBattleReplayPacket` |
| 战斗 | `POST /api/match/watch_done` | 播完/跳过战斗，推进下回合 | 请求：`match_id, turn`；响应：`MatchModel + BuildModel` |
| 对局 | `POST /api/match/abandon` | 中途认输/放弃对局 | 请求：`match_id`；响应：终局结算摘要 |
| 回放 | `GET /api/history/matches` | 查询近期对局与战报列表 | 响应：对局摘要与`battle_id`列表 |
| 测试 | `POST /api/debug/simulate` | **演武测试专用模拟接口** | 请求：`FStartBattleData + seed?`；响应：`FBattleReplayPacket` |

**WebSocket长连接（`GET /ws?token=<JWT>`）**：
- 仅用于服务端单向推送轻事件通知（客户端收到后按需刷新UI或拉取战报）：
  - `room_updated`（双人房成员加入/退出/房主开局）
  - `match_changed`（`match_id, version, state, turn, turn_end_unix_ms, opponent_ready, battle_id?`）
  - `pong`（心跳保活，每15秒一次，断线指数退避自动重连并调`GET /api/match/{id}`校准）

### 5.3 权威战报剧本结构（`FBattleReplayPacket`）

一份战报即可驱动整场Spine2D演出、HUD刷新、倍速、跳过与历史回放：

```json
{
  "battle_id": "btl_20261204_0001",
  "protocol_version": 1,
  "seed": 20261204,
  "round_cap": 30,
  "initial_sides": {
    "myself": {
      "display_name": "无名剑修",
      "character": { "unit_tag": "Battle.Unit.Myself.Character", "spine_tag": "Unit.Spine.Character.Friendly", "scale": 1.0, "max_hp": 12450, "hp": 12450, "max_energy": 10000, "attack": 2460, "defense": 885, "speed": 320 },
      "pet": { "unit_tag": "Battle.Unit.Myself.Pet", "name": "灵狐", "spine_tag": "Unit.Spine.Pet.P1110010", "scale": 1.0 }
    },
    "enemy": { "...同上结构..." }
  },
  "steps": [
    { "seq": 1, "type": "RoundStart", "round": 1 },
    {
      "seq": 2,
      "type": "Action",
      "round": 1,
      "actor_team": "Myself",
      "actor_unit_tag": "Battle.Unit.Myself.Character",
      "skill_tag": "Battle.Trick.Normal.Default",
      "anim_slot": "Attack",
      "cast_effect_tag": "",
      "projectile_effect_tag": "",
      "hit_effect_tag": "Battle.Effect.FireHit",
      "is_combo_hit": false,
      "is_counter": false,
      "outcomes": [
        {
          "target_team": "Enemy",
          "target_unit_tag": "Battle.Unit.Enemy.Character",
          "hit": true,
          "crit": true,
          "dodged": false,
          "damage": 3120,
          "shield_absorbed": 0,
          "hp_loss": 3120,
          "heal": 249,
          "stunned": false,
          "actor_hp_after": 12450,
          "actor_energy_after": 2000,
          "target_hp_after": 8080,
          "target_shield_after": 0,
          "target_energy_after": 2785,
          "target_states": ["Battle.State.Burn"]
        }
      ]
    },
    { "seq": 3, "type": "StunSkipped", "round": 2, "actor_team": "Enemy", "actor_unit_tag": "Battle.Unit.Enemy.Character" },
    { "seq": 4, "type": "DotTick", "round": 2, "target_team": "Enemy", "damage": 720, "target_hp_after": 7360, "target_states": ["Battle.State.Burn"] },
    { "seq": 5, "type": "UnitDied", "round": 6, "actor_team": "Enemy", "actor_unit_tag": "Battle.Unit.Enemy.Character" }
  ],
  "result": {
    "end_reason": "Success",
    "winner": "Myself",
    "end_round": 6,
    "max_round": 30,
    "myself_lives_delta": 0,
    "myself_victories_delta": 1
  }
}
```

**演出推进契约**：
- 播放器按`seq`严格顺序执行；遇`Action`步骤先播施法者`anim_slot`动画并生成`cast_effect_tag`；
- 等到`UCleanSoftTissueUnitVisualComponent::OnAnimationEvent("show")`触发时（无事件骨骼则以动画完成兜底），按`outcomes`一次性应用受击动画、`hit_effect_tag`、飘字、血条/护盾/能量终值（`*_after`字段作权威纠偏，绝不累加漂移）与状态徽标；
- 点`Skip`时立刻停止当前动画、将双方数值刷到最终态、直接弹出结算层。

### 5.4 SQLite核心表结构（单文件零运维）

| 表名 | 核心字段 | 用途 |
| --- | --- | --- |
| `users` | `id (PK), display_name, elo_rating, created_at, updated_at` | 玩家主档案 |
| `user_identities` | `provider ("guest"\|"steam"), external_id, user_id (FK), UNIQUE(provider, external_id)` | 多平台身份绑定（V1游客，M5无缝挂Steam） |
| `matches` | `id (PK), mode, state, current_turn, max_lives, target_victories, turn_duration_sec, turn_end_unix_ms, winner_user_id, created_at` | 对局主表 |
| `participations` | `id (PK), match_id (FK), user_id (FK), state, lives, victories, losses, build_json, version, last_battle_id, updated_at` | 玩家在某局中的状态与建队棋盘 |
| `rooms` | `room_code (PK), host_user_id, guest_user_id, match_id, settings_json, status, created_at` | 双人房间码管理 |
| `ghost_snapshots` | `id (PK), user_id, turn, victories, snapshot_json, power_score, created_at`（建`(turn, victories)`复合索引） | **随机匹配异步真人幽灵池** |
| `battles` | `id (PK), match_id, turn, attacker_user_id, defender_user_id, seed, winner_side, replay_json, created_at` | 战报归档与历史回放 |

### 5.5 共享CSV配置源增量规范（`Game/Config/Csv/`）

- **现有表微调**：
  - `DT_Pet_Import.csv`、`DT_Occultism_Import.csv`：已有`Quality (1~5)`直接映射为`ShopTier`。
  - `DT_Trick_Import.csv`：为主动大招新增`ShopTier (1~5)`列（普通攻击/反击/死亡/灵宠技填`0`不进商店池）；为`Battle.Trick.Active.ZhanXian`新增标准条件/缩放配置（如`ScaleStat=SelfLostHpRatioBonus`）替代原Lua钩子。
- **新增3张CSV**：
  - `DT_Pill_Import.csv`：丹药配置（`PillTag, DisplayName, ShopTier, Price, StatTag, AddFlatValue, IconPath`）。
  - `DT_ShopRule_Import.csv`：商店等级`1~5`规则（`ShopTier, UnlockTurn, SlotCount, RollCost, FreeRollsPerTurn, TurnGold, TierWeightsJson, StarMultipliersJson`）。
  - `DT_SoloStage_Import.csv`：单机爬塔第`1~15`回合的预设AI/Boss阵容配置（同时兼作随机匹配幽灵池冷启动的种子对手）。

---

## 6. 精确权限门清单

核对`Docs/Architecture/prototype_permissions.yaml`现状：**全表128个节点当前权限均为`YES`，无任何`NO`节点阻塞**；全程不修改`Game/Plugins/`下任何文件。

- **需修改的既有文件（全部`YES`）**：
  - `Game/Source/CleanSoftTissue/CleanSoftTissue.Build.cs`（Public依赖新增`HTTP`、`WebSockets`；M1退役GAS战斗后精简无关依赖）
  - `Game/Source/CleanSoftTissue/Public/Gameplay/CleanSoftTissueConfigRows.h`（新增`ShopTier`、丹药/商店/关卡行结构）
  - `Game/Source/CleanSoftTissue/Public/Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h`（保留基础枚举与属性结构，兼容演武测试传参）
  - `Game/Source/CleanSoftTissue/Lua/common/data.lua`、`WBP_MainShell.lua`、`PageBattlePrep.lua`、`WBP_BattleHUD.lua`
  - `Game/Config/DefaultGameplayTags.ini`、`Game/Config/DefaultEngine.ini`
- **新增C++/Lua/服务端文件（未收录默认`YES`）**：
  - `Server/**`（Go轻服务端全部源码与脚本）
  - `Base/Support/Network/*`、`Gameplay/Match/*`、`Gameplay/Lobby/*`、`Gameplay/Battle/CleanSoftTissueBattleReplayTypes.h`、`CleanSoftTissueBattleStageComponent.*`、`CleanSoftTissueBattlePlaybackComponent.*`、`CleanSoftTissueScenarioBattleTest.*`
  - `Lua/UserWidget/Lobby/*`、`Lua/UserWidget/Match/*`
- **待退役删除文件（M1验收后执行，全部`YES`）**：
  - `Gameplay/Battle/Abilities/*`、`Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattle*`（保留纯Tag声明按需精简）、`Gameplay/Battle/Framework/Common/CleanSoftTissueBattleHelper.*`、`Lua/gameplay/battle/skills/*`

---

## 7. 分期实施路线图与验收标准

按“**每一期都能进UE编辑器实测闭环、不积压大爆炸风险**”拆为6期：

| 阶段 | 核心交付内容 | 验收标准（用户进编辑器实测） |
| --- | --- | --- |
| **M0：环境与配置真源** | 安装本机Go工具链；完善`Game/Config/Csv/`（补`ShopTier`与3张新CSV）；搭建`Server/`工程骨架并直读CSV校验通过 | 运行`Server/scripts/run_local.bat`，启动日志显示全部CSV加载成功、`GET /health`返回200 |
| **M1：战报统一管线与演武测试切换** | Go端实现完整战斗模拟器（速度队列+六维六抗+8类原子效果+斩仙剑诀缩放）与`POST /api/debug/simulate`；UE端引入`HTTP`模块、拆出`BattleStageComponent`与`BattlePlaybackComponent`；将演武测试切到战报演出并支持`1x/2x/3x`与`Skip`；验收后执行减法清单退役旧GAS战斗代码 | 进演武测试自由配装点击开战，可流畅播完服务端下发战报，血条/护盾/能量/暴击/闪避/灼烧/眩晕/灵宠/特效与倍速跳过全部正常；`Tools\build.bat`编译通过 |
| **M2：游客登录 + 商店构筑 + 单机游玩闭环** | Go端落地SQLite建表、游客JWT登录、统一`ShopTier`商店5动作接口与单机AI爬塔；UE端落地`MatchSubsystem`、`Scenario.Lobby`、`Scenario.Match`与大厅/商店/结算UI | 客户端自动游客登录→进“单机游玩”→买宠/招式/秘术/丹药、刷商店、冻结、同名升星、卖出→开战播战报→扣心/涨胜场→打到10胜或0心结算全闭环 |
| **M3：随机匹配（异步真人幽灵池）** | Go端落地`ghost_snapshots`沉淀与按`(turn, victories)`抽样（池空自动回退AI快照）、连胜/胜率记录与历史战报重播 | 点“随机匹配”每回合0秒秒匹对手，多打两局后能匹配到此前局提交的真实玩家阵容，可在战报历史中重看往期战斗 |
| **M4：WebSocket + 双人对战（房间码1v1）** | Go端落地WebSocket Hub、房间码建房/进房/开局、60s倒计时+3s宽限自动锁阵容、双方观看同步与掉线重连；UE端引入`WebSockets`与双人房UI/重连恢复 | 本机双开两个UE游客实例→A建房报4位房间码→B进房→同桌倒计时买东西→双方Ready或超时自动同步播同一场战报→关掉其中一个客户端重开可无缝恢复当前对局 |
| **M5：Steam登录接入与云服务器发布** | 接入`POST /api/auth/steam`（Steam Auth Session Ticket校验）与Linux一键交叉编译发布脚本 | Steam环境自动免注册登录；Go单文件部署至云主机后异地好友凭房间码成功1v1对战 |
