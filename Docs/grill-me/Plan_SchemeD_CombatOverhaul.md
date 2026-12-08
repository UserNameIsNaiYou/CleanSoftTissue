# Plan：方案D单主角斩首制×动态堆栈五单位×属性派生战斗重构蓝图

> 记录时间：2026-12-08。读者：人+AI。状态：生效。
> 决策依据：`AGENTS.md`、`ADR_0008`、`ADR_0009`、`Docs/GLOSSARY.md`、`Docs/Architecture/prototype_permissions.yaml`。

---

## 1. 目标与减法清单

将`CleanSoftTissue`的战斗与商店构筑从“1v1站桩换血+纯白值找零丹+8模版换皮秘术”升级为**方案D（单主角斩首制×动态堆栈至多5单位×土豆兄弟属性派生）**，按**Phase 1（底座、属性派生、商店博弈、9接缝与20局标定）→ Phase 2（5单位动态堆栈战场与ISMC轻量召唤渲染）**两期平滑落地。

### 1.1 明确不做（减法清单）

- **不做**场外购买多只常驻灵宠（严格限购0~1只，其余全部由场内召唤生成，控制商店复杂度与同屏Spine硬上限≤4）。
- **不做**10套重型Spine同屏或启用Paper2D插件（场内0~8只召唤物统一走`UInstancedStaticMeshComponent（ISMC）`+单张`2048×2048`合批图集+`PerInstanceCustomData`）。
- **不做**固定死锁前中后排网格（采用SAP式动态堆栈战列，所有单位位置随入位与阵亡动态变化）。
- **不做**UE客户端自动化测试或蓝图逻辑（仅在`Server/`补Go战斗核单测，UE侧坚持编译通过+编辑器实测）。
- **Phase 1明确不做**：不在Phase 1急于改UE舞台多单位渲染或放开场上5单位生成；Phase 1先在现有舞台上打透“属性派生+双面丹药+商店触发+去换皮秘术”的构筑乐趣并完成20局数值标定，同时在Go端预埋9个低成本接缝。

---

## 2. 核心玩法与规则定稿

### 2.1 唯一主角斩首制与终局边界

- **唯一主角**：每方必须有且仅有1个主角（`IsHero = true`，不可卖出、不可替换、不可空缺），承载完整属性、护盾、能量与主动大招，是全军属性派生源泉。
- **主角死即终局**：任意一方主角`HP <= 0`触发死亡行动，播完死亡动作后**立刻结算整场胜负**，无论本方或敌方场上剩余多少存活灵宠与召唤物。
- **双主角同归于尽**：若单一步骤（如反伤、亡语爆破）导致双方主角同时归零，判定为**平局（`Draw`）**，双方均不扣心、不涨胜场。
- **回合上限、天劫配置化与超时裁定**：`MaxRoundLimit`与`CataclysmStartRound`（天劫起始回合，触发后每回合叠加最终伤害+20%/层、治疗与护盾效率-10%/层）**必须进入配置表，严禁写死代码常量**，具体数值待Phase 1末20局真实构筑实测后结合现网行动条回合口径标定。另注：现网超时默认判敌方胜（`EndTimeout -> TeamEnemy`），Phase 2进入多单位动态战场前须结合20局标定结果重议超时裁定规则（平局或按主角剩余血量占比裁定）。

### 2.2 动态堆栈战列、入位策略与寻靶破例

参考《Super Auto Pets》堆栈保护模型，单方存活单位构成一条**动态有序序列（`Stack[0..N-1]`，`N <= 5`）**，`Pos 0`为最前排，依次向后延展：

1. **所有单位位置均不固定**：主角与常驻灵宠均不锁死槽位。默认开局顺序由配置与灵宠倾向决定（如灵宠选“护主在前”则`[Pet, Hero]`，选“协战在后”则`[Hero, Pet]`）；战中任何召唤或位移技能均可改变队列顺序，单位阵亡后后方单位自动前移补位，保证序列紧凑无空洞。
2. **默认严格打最前面（`FrontFirst`）**：所有普通攻击、反击与常规单体技能，**只可以攻击敌方当前最前面的存活单位（`Pos 0`）**。只有当主角身前的所有单位被清空（主角暴露至`Pos 0`）时，常规攻击才能直接打中主角。
3. **召唤入位策略（`SpawnPlacement`）**：由召唤技能或位移技能数据声明，决定新单位插入动态堆栈的精确位置：

| 策略枚举 | 语义 | 典型战术用途 |
| --- | --- | --- |
| `PushFront` | 插入队首（成为新`Pos 0`） | 紧急插前挡刀、炮灰碰瓷、献祭亡语挡关键爆发 |
| `InsertBeforeHero` | 插入己方主角当前下标之前（紧贴主角前方） | 为主角筑起贴身护卫墙而不打乱更前方的炮灰序 |
| `InsertBehindHero` | 插入己方主角当前下标之后（主角保护它） | 保护脆皮光环/远程/充能召唤物免遭常规攻击 |
| `PushBack` | 压入队尾（`Pos N`） | 后排叠层输出、规避穿刺波及 |

4. **极少数技能破例（`TargetPolicy`）**：仅极少数高阶主动大招或特殊秘术允许突破`FrontFirst`限制：

| 寻靶策略 | 规则定义 | 战术克制定位 |
| --- | --- | --- |
| `FrontFirst`（默认） | 仅命中敌方`Pos 0`存活单位 | 日常普攻、反击、常规技与大部分灵宠/召唤物普攻 |
| `SweepAll` | 同时命中敌方全部存活单位（含主角与从属） | AOE清场大招（如离火焚天），专克脆皮人海召唤流 |
| `Pierce` | 命中`Pos 0`同时按配置比例（默认50%）穿透波及`Pos 1`或敌方主角 | 破阵穿刺技，削弱前排同时压低主角血线 |
| `LockHero` | 无视堆栈位置直接锁定敌方主角 | 极少数高代价斩首大招/疾影道体专属，专克龟缩保核流 |
| `SnipeBack` | 直接锁定敌方队尾（`Pos Last`）存活单位 | 狙杀躲在主角身后的核心光环灵宠/脆弱辅助召唤物 |

### 2.3 编制上限、常驻灵宠独立化与满员溢出

- **单方编制硬上限**：`MaxUnitsPerTeam = 5`（1主角+0~1场外常驻灵宠+场内召唤物总数`<= 5`）。
- **常驻灵宠独立化**：场外购买的常驻灵宠（1槽，3金，可升Lv1~Lv3）自Phase 2起升级为拥有独立`HP/MaxHP/Attack/Defense/Speed`的参战单位，参与堆栈承伤与速度队列行动，战中阵亡触发`OnSelfDied/OnAllyDied`并退场，下回合备战期自动满血复活。
- **场内召唤物特性**：拥有独立血攻与速度（默认继承主角当前属性按配置系数派生），无独立能量条（大招归属主角，防止演出抢戏），仅本场有效；普通杂兵召唤物不触发反击。
- **满员溢出策略（`OverflowPolicy`）**：当己方存活单位数已达5个再次触发召唤时，按召唤配置确定性转化收益，严禁静默丢失：
  - `MergeStrongest`（默认，灵体融合）：将新召唤物`60%`攻血永久并入己方存活最强/同类召唤物并回血`30%`（单单位上限融合5层）；
  - `ShieldHero`（护主灵盾）：将新召唤物`80%`最大生命转化为己方主角护盾；
  - `ExplodeEnemy`（溢灵爆破）：立即化作灵爆按自身`TargetPolicy`造成`120%`攻击力伤害（或`30%`最大生命伤害）并触发其自身亡语。

### 2.4 速度路程队列与Brotato属性派生引擎

1. **行动调度与回合数口径**：保留现网`RoundDistance = 10000`速度路程队列并扩展至最多5v5动态增删；召唤进场按`10000 / Speed`入队（带【疾行】标签首次前置50%路程），从属阵亡立刻移出队列；连锁触发设硬上限`MaxChainDepth = 8`防止递归死循环。**口径说明（T-008实测确认）**：现网速度路程队列中，每推进1个新排队行动恰好累积1回合路程（实测`400 vs 100`速度差下慢方第4回合才首次出手），因此实际存在`回合数 ≈ 总行动次数 ÷ 单方单位数`关系；这也是`MaxRoundLimit`与`CataclysmStartRound`必须配置化、不可按传统“全员轮动一次=1回合”直觉写死常量的根本依据。
2. **修复双口径数学底座**：
   - 基础四维（攻/防/血/速）保留`AddFlat`与`AddPercentBps`双模式；
   - **六维六抗、爆伤/爆抗、最终增减伤、灵宠增减伤、治疗加成一律统一为绝对万分比`AddFlat`**，彻底消除`resolve.go:325`对比例属性乘基数稀释及0抗性恒失效问题；
   - **支持受控负值与溢出读取**：概率掷骰前钳制至`[0, 10000]`，但属性派生公式可读取原始负值（如负闪避零代价白嫖）与超100%溢出值（如溢出暴击按`1:1.5`转爆伤）。
3. **主角属性派生（4大核心流派骨架）**：
   - 开局3选1【道体（`DaoBody`）】充当核心派生枢纽（第5回合可3选1副心法强化），配合商店【双面正负丹药】与【商店触发秘术】驱动以下4大流派（Phase 1即可先在单核验证派生数值，Phase 2完整接通5单位召唤）：
     - **万兽真君（`DaoBody.WanShou`，御灵堆栈流）**：**Phase 1生效**：主角每`100`防御→`+350 bps`灵宠伤害加成（上限`+14000 bps`），每回合初获得`主角防御×120%`护盾；代价：主角自身攻击`-2500 bps`（`-25%`）。**Phase 2追加**：每`100`防御令召唤物继承生命`+4%`（上限`+160%`）、继承防御`+5%`，每回合初自动`PushFront`召唤护卫灵傀（满员`MergeStrongest`）。
     - **绝影剑尊（`DaoBody.JueYing`，极速斩首流）**：**Phase 1生效**：主角每高出敌方主角`10`点速度→`+250 bps`暴击（上限`+6000 bps`），溢出暴击按`1:1.5`转爆伤（上限`+12000 bps`）；代价：最大生命`-1500 bps`（`-15%`）。**Phase 2追加**：主动大招获得`LockHero`斩首特性，单方单位上限降至`3`。
     - **炼傀魔尊（`DaoBody.LianKui`，献祭爆破流）**：**Phase 1生效**：主角每`1000`最大生命→灼烧/DoT伤害倍率`+1200 bps`（上限`+18000 bps`），单次掉血超过最大生命`10%`额外回能`600`；代价：主角闪避锁定`0`且治疗加成固定`-4000 bps`（`-40%`）。**Phase 2追加**：己方从属阵亡或溢出时全屏造成其`30%`最大生命伤害并为主角回能`1500`。
     - **无垢剑体（`DaoBody.WuGou`，孤狼单核流）**：场上每空置`1`个从属位（上限4格），主角获得`+1200 bps`最终增伤与`+900 bps`最终减伤，且每`100`防御→`+180 bps`反击率（上限`+5000 bps`）并附加`75%`防御真伤；代价：禁止在战内召唤任何单位（卖宠空场吃满孤狼乘区）。

---

## 3. 全局架构与结算时序

### 3.1 方案D核心数据与渲染分层拓扑

```mermaid
flowchart TD
    subgraph CSV["单一配置真源 (Game/Config/Csv/)"]
        T1["DT_DaoBody（新增·道体派生）"]
        T2["DT_Pill（重构·双面正负词条）"]
        T3["DT_Occultism / DT_Trick（修正口径+商店/堆栈策略）"]
        T4["DT_Summon（Phase 2·召唤物模板与溢出策略）"]
    end

    subgraph SRV["Go权威服务端 (Server/)"]
        SHOP["ShopEngine（道体3选1 / 商店触发 / 双面丹药 / 派生预览）"]
        DER["DerivedStatEvaluator（实时属性派生+溢出/负值/空槽算子）"]
        SIM["BattleSimulator（5v5速度队列+动态堆栈+TargetPolicy+Overflow）"]
        FLIP["FlipReplay（前缀替换镜像翻转，支持任意动态UnitTag）"]
        TEST["Go战斗核单测套件（*_test.go + 20局批量标定脚本）"]
        SHOP --> DER
        SIM --> DER
        SIM --> FLIP
        TEST --> SIM
        TEST --> SHOP
    end

    subgraph UE["UE5.8客户端 (Game/)"]
        UI["CleanSoftTissueShopWidget（道体选卡/双面丹/派生面板/灵宠前后位）"]
        PB["BattlePlaybackComponent（消费召唤/移位/溢出/非致命阵亡/多目标）"]
        STG["BattleStageComponent（OrthoWidth=1080，1维5槽动态堆栈）"]
        SPINE["重型Spine层（主角×2 + 常驻灵宠×0~2，硬上限≤4）"]
        ISMC["ISMC轻量召唤层（0~8召唤物，单张2048图集+PerInstanceCustomData）"]
        PB --> STG
        STG --> SPINE
        STG --> ISMC
    end

    CSV --> SRV
    CSV --> UE
    SRV <-->|"HTTP + WS + BattleReplayPacket"| UE
```

### 3.2 单次行动、寻靶、召唤溢出与斩首结算时序

```mermaid
sequenceDiagram
    participant Q as ActionQueue（速度路程队列）
    participant D as DerivedStat（实时派生器）
    participant T as TargetResolver（堆栈寻靶）
    participant S as StackFormation（单方≤5动态堆栈）
    participant P as ReplayPacket（战报步骤流）

    Q->>D: 取出最高优先级单位，重算实时派生属性与阈值
    D->>T: 按技能TargetPolicy（默认FrontFirst）寻靶
    alt FrontFirst（常规攻击）
        T->>S: 锁定敌方Stack[0]（最前存活单位）
    else 极少数技能破例（LockHero / SweepAll / Pierce / SnipeBack）
        T->>S: 按破例策略返回主角/全体/穿透目标列表
    end
    T->>P: 落地伤害/暴击/闪避/灼烧/护盾与事件回调
    opt 触发召唤技能（SummonUnit）
        alt 己方存活数 < 5
            S->>S: 按SpawnPlacement插入指定下标，刷新Stack顺序
            S->>Q: 新召唤物按速度入队
            S->>P: 写入StepUnitSpawned（含插入下标与VisualTemplate）
        else 己方存活数 == 5（满员溢出）
            S->>P: 按OverflowPolicy执行融合/护主盾/溢灵爆破，写入StepUnitOverflow
        end
    end
    opt 任意单位HP <= 0
        alt 该单位为Hero（主角）
            S->>P: 立即插队Death并结算胜负（双主角同归判Draw）
        else 该单位为Pet或Summon（从属）
            S->>Q: 移出行动队列，触发OnSelfDied/OnAllyDied亡语
            S->>S: 从Stack移除，后方单位自动前移补位
            S->>P: 写入StepUnitDied（NonFatal=true）
        end
    end
```

---

## 4. 配置表、战报协议与ISMC渲染变更草案

### 4.1 共享CSV表结构变更（`Game/Config/Csv/`）

| 配置表 | 阶段 | 核心变更内容 |
| --- | --- | --- |
| `DT_DaoBody_Import.csv` | **Phase 1新增** | `DaoBodyTag, DisplayName, Description, IconPath, DerivedRulesJson, PenaltiesJson, MaxUnitsOverride, bForbidSummon, OnBattleStartSkillTag, OnRoundStartSkillTag` |
| `DT_Pill_Import.csv` | **Phase 1重构** | 保留单字段兼容同时新增`ModifiersJson`（支持正负多词条配列与`IsNextBattleOnly`临时反制符标志）、`TagCategory`（流派/反制分类） |
| `DT_Occultism_Import.csv` | **Phase 1修订** | 修复全部14处概率型`AddPercentBps`→`AddFlat`并回归调优；新增`ShopTriggerTiming`（`OnBuy/OnSell/OnRoll/OnTurnEnd`）与`ShopEffectJson`；Phase 1先落地首批核心商店/派生秘术，逐步替换冗余换皮条目 |
| `DT_Trick_Import.csv` | **Phase 1修订** | 修复5处概率型`AddPercentBps`→`AddFlat`（重点压低噬金虫击晕叠层防无限控）；新增`TargetPolicy`列（默认`FrontFirst`，为少数大招标定`SweepAll/Pierce/LockHero/SnipeBack`） |
| `DT_Summon_Import.csv` | **Phase 2新增** | `SummonTag, DisplayName, VisualAtlasIndex, BaseAttackRatioBps, BaseDefenseRatioBps, BaseMaxHpRatioBps, BaseSpeedRatioBps, SpawnPlacement, TargetPolicy, OverflowPolicy, DeathSkillTag` |

### 4.2 战报协议与镜像翻转扩展（Phase 1先铺接缝，Phase 2全面启用）

- **`SideInfo`结构体（接缝#4）**：兼容旧`Character/Pet`同时引入标准结构`Hero *UnitSnapshot`与`Companions []*UnitSnapshot`（含`SlotIndex`、`IsHero`、`CanBeTargeted`、`VisualKind`、`AtlasIndex`）。
- **`UnitTag`命名规范与`flip.go`前缀翻转（接缝#5）**：所有参战单位标签统一以`Battle.Unit.Myself.*`或`Battle.Unit.Enemy.*`开头（如`Battle.Unit.Myself.Summon.1`）；`flipUnitTag`改为字符串前缀互换，彻底杜绝动态单位漏翻。
- **战报快照去重开关（接缝#8）**：为支持最多10单位同屏且避免战报体积暴涨，`Step`/`Outcome`支持按需仅输出发生变化单位的增量快照（`CompactSnapshots`模式），压低双人联机与回放存储开销。

### 4.3 舞台镜头、动态堆栈坐标与三层视觉分级规格（Phase 2，T-009实查定稿）

1. **正交镜头与安全净空定标**：
   - `StageCameraOrthoWidth`由旧值`900.0f`正式定稿为**`1080.0f`**（`1 UE cm = 1 px @ 1080p`），全可视区`X∈[-960,+960]`、`Z∈[-410,+670]`，扣除顶底HUD后的安全净空为`Z∈[-200,+365]`。
   - 从属单位随身血条锚点固定为**`单位脚底Z+175cm`**；召唤进场与阵亡前移补位统一走**`0.22s EaseOut`**平滑插值。
2. **1维5槽动态堆栈精确坐标（己方半场，敌方X坐标取反镜像）**：
   - 按主角实测包围盒`326.6×363.3cm`校准，确保主角站位在`Pos 0~Pos 4`任意槽位时均不撞顶栏、不出屏、无穿插成团：

| 堆栈位置 | 战术语义 | 己方坐标`(X, Y, Z)` | 敌方镜像坐标`(X, Y, Z)` |
| --- | --- | --- | --- |
| `Pos 0` | 最前受击位 | `(-155.0, +20.0, -100.0)` | `(+155.0, +20.0, -100.0)` |
| `Pos 1` | 次前位 | `(-300.0, +10.0, -80.0)` | `(+300.0, +10.0, -80.0)` |
| `Pos 2` | 中位 | `(-445.0, 0.0, -60.0)` | `(+445.0, 0.0, -60.0)` |
| `Pos 3` | 次后位 | `(-590.0, -10.0, -40.0)` | `(+590.0, -10.0, -40.0)` |
| `Pos 4` | 最后末位 | `(-735.0, -20.0, -20.0)` | `(+735.0, -20.0, -20.0)` |

3. **三层渲染分级、12宠缺轨兜底与归一化定标**：
   - **主角（固定2套Spine）**：`1.0x`标准缩放，随动态堆栈位置平滑插值站位。
   - **常驻灵宠（0~2套Spine，同屏重型Spine总计严格`<= 4`）**：
     - **缺轨实查与通用程序兜底**：经资产核查，`12/12`套灵宠Spine均缺失`attack`、`hit`、`death`动画轨（其中`P1150090`、`P1150100`还缺`run`轨），但全部`skill`轨的`show`打击帧事件齐全。客户端播放层统一执行兜底：`attack`自动回退播`skill`；`hit`走`0.12s`闪白+`-14cm`弹性后仰；`death`走立即冻结骨骼+亡语化烟+`0.40s`溶解沉降；`run`缺失走`idle`悬浮平移。
     - **12套灵宠精确`VisualScale`定标值**：`111001:1.20`、`111003:1.35`、`112002:1.15`、`112005:1.30`、`113001:1.10`、`113006:0.95`、`114001:0.75`、`114004:0.75`、`115001:0.72`、`115003:0.68`、`115009:0.70`、`115010:0.62`。
   - **场内召唤物（0~8只ISMC轻量实例）**：由`BattleStageComponent`统一持有一个`UInstancedStaticMeshComponent`，绑定单张`2048×2048`合批图集（支持首批8~16格召唤法相/剑影/灵傀/符兵切图），通过`PerInstanceCustomData`传递`UVTileIndex / Facing / FlashAlpha / DissolveProgress / ScalePulse`，由Tick驱动受击闪白、前冲攻击与消散溶解，不生成额外Spine或Paper2D组件。

---

## 5. 精确权限门清单

核对`Docs/Architecture/prototype_permissions.yaml`现状：**全表128个节点权限均为`YES`，无任何`NO`节点阻塞**；全程不修改`Game/Plugins/`下任何文件。

- **本轮文档落盘（T-007）改动清单（纯`Docs/`）**：
  - `Docs/GLOSSARY.md`（更新术语与边界）
  - `Docs/Decisions/ADR_0009_方案D单主角斩首与动态堆栈五单位架构.md`（新增ADR）
  - `Docs/grill-me/Plan_SchemeD_CombatOverhaul.md`（新增定稿蓝图）
  - `Docs/README.md`（更新文档索引）
- **Phase 1后续代码与配置拟改动范围（全部`YES`/未收录默认`YES`）**：
  - Go服务端：`Server/internal/config/*`、`Server/internal/battle/*`（含新增`*_test.go`）、`Server/internal/shop/*`、`Server/internal/match/*`
  - 共享配置表：`Game/Config/Csv/DT_DaoBody_Import.csv`（新增）、`DT_Pill_Import.csv`、`DT_Occultism_Import.csv`、`DT_Trick_Import.csv`、`DT_Character_Import.csv`、`DT_ShopRule_Import.csv`
  - UE客户端（Phase 1轻量UI增量）：`CleanSoftTissueConfigRows.h`、`CleanSoftTissueMatchTypes.h`、`CleanSoftTissueMatchSubsystem.*`、`CleanSoftTissueShopWidget.*`、`CleanSoftTissueBattleReplayTypes.h`
- **Phase 2后续代码与配置拟改动范围（全部`YES`/未收录默认`YES`）**：
  - Go服务端：`Server/internal/battle/`动态堆栈召唤与溢出完整逻辑、`Server/internal/shop/`灵宠前后位配置
  - UE客户端：`CleanSoftTissueBattleStageComponent.*`（动态堆栈坐标+ISMC召唤物渲染）、`CleanSoftTissueBattlePlaybackComponent.*`（召唤/溢出/移位/非致命死亡演出）、`WBP_BattleHUD.lua`（从属轻量血条与斩首/融合提示）

---

## 6. 分期施工清单与验收标准

### 6.1 Phase 1：数学底座、属性派生、商店博弈与9接缝（当前立即启动）

#### （1）必须预留的9个低成本接缝（将Phase 2返工率压在5%~8%）

| 编号 | 接缝名称 | Phase 1落地要求 | Phase 2收益 |
| --- | --- | --- | --- |
| 1 | 阵亡与终局解耦 | 拆分`onUnitDied`：区分`IsHero`致命终局与非主角退场清理队列 | Phase 2从属阵亡与亡语直接接入，零重写终局 |
| 2 | 策略寻靶接口 | `resolveTargets(caster, policy)`统一返回`[]*unit`切片而非单指针 | Phase 2直接插拔`FrontFirst/SweepAll/Pierce/LockHero/SnipeBack` |
| 3 | 单位身份元字段 | `unit`与`UnitInput`内置`SlotIndex / IsHero / CanBeTargeted`字段 | Phase 2启用堆栈顺序与灵宠可受击零改结构 |
| 4 | 战报阵营数组化 | `SideInfo`支持`Hero`+`Companions[]`（兼容旧`Character/Pet`读取） | Phase 2多单位快照无缝下发，客户端无需破协议 |
| 5 | 镜像前缀翻转 | `flip.go`的`flipUnitTag`改为`Myself.<x> <-> Enemy.<x>`前缀替换 | Phase 2任意动态召唤`UnitTag`自动支持双人镜像 |
| 6 | 战中动态入列口 | 抽离通用`addUnit(team, input, placement)`统一开场与战中造兵路径 | Phase 2动态召唤复用全部属性初始化与入队校验 |
| 7 | 上限参数配置化 | `MaxRoundLimit`、`CataclysmStartRound`与`MaxUnitsPerTeam`（5）必须进配置表不得写死常量，具体回合阈值待20局标定 | 适配`回合数 ≈ 总行动次数 ÷ 单方单位数`口径，方便平衡微调与多单位扩容 |
| 8 | 战报快照去重开关 | `buildPacket`预留`CompactSnapshots`增量开关，避免多单位战报膨胀 | Phase 2 10单位满编战斗包体可控 |
| 9 | 派生上下文扩展参 | `DerivedContext`结构体传入双方存活列表、空槽数与速度差 | Phase 2孤狼空槽、友军数量、召唤继承零改签名 |

#### （2）Phase 1核心交付与验收标准
1. **数值口径修复与Go单测全绿**：修复19处概率型`AddPercentBps`并完成数值回归调优；`go test ./...`覆盖双口径叠加、负值钳制与派生读取、4道体派生公式、商店触发、9个接缝与镜像翻转。
2. **构筑乐趣闭环**：落盘首批4个道体、16颗双面正负丹药、6张商店触发秘术与`CleanSoftTissueShopWidget`道体3选1/派生明细/双面丹展示；`Tools\build.bat`编译通过。
3. **20局真实构筑实测标定门槛（进入Phase 2的硬闸门）**：
   - 使用Go批量模拟脚本+编辑器手玩合计完成至少**20局覆盖4大流派的完整对局标定**；
   - 核心流派胜率分布收敛在合理区间（无单一道体/丹药形成90%+无脑必选解，无无限眩晕或递归死循环）；
   - 依据20局实测日志标定并敲定`MaxRoundLimit`与`CataclysmStartRound`配置值（确保不秒杀过快、也不拖入超时膀胱局），记录超时裁定重议结论，且玩家主观实测确认“买双面丹+叠派生+商店触发”已明显产生构筑取舍爽感。

### 6.2 Phase 2：五单位动态堆栈战场与ISMC渲染（20局标定通过后启动）

1. **Go服务端**：开启`DT_Summon_Import.csv`、常驻灵宠独立血条可战死、动态堆栈插入/补位（`PushFront/InsertBeforeHero/InsertBehindHero/PushBack`）、满员5单位3种`OverflowPolicy`、极少数技能`TargetPolicy`破例与重议后的超时裁定规则，补齐5v5堆栈单测。
2. **UE5客户端**：`BattleStageComponent`落地`StageCameraOrthoWidth=1080.0f`、1维5槽动态堆栈坐标（`0.22s EaseOut`补位）、12套灵宠缺轨兜底与`VisualScale`定标及`ISMC`单张`2048×2048`合批召唤层；`BattlePlaybackComponent`与`WBP_BattleHUD.lua`落地召唤/补位/融合/溢灵爆破/斩首预警演出与`Z+175cm`从属轻量血条；实测5v5满编战斗帧率、可读性与双人房镜像同步达标。
