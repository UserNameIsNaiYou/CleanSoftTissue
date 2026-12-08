# Plan：方案D Phase 2 完整内容与CSV配表规格书

> 记录时间：2026-12-08。读者：人+AI。状态：生效。
> 决策依据：`AGENTS.md`、`ADR_0009`、`Docs/grill-me/Plan_SchemeD_CombatOverhaul.md`、`Server/internal/config/rows.go`、`Server/internal/battle/rules.go`。

---

## 0. 全局枚举、属性结算公式与安全边界（供T-023编码与落盘CSV直用）

### 0.1 统一枚举契约（全表严格大小写一致）

- **`SpawnPlacement`（动态堆栈插入策略）**：
  - `PushFront`：插入队首成为新`Pos 0`（最前受击位）；
  - `InsertBeforeHero`：插入己方主角当前下标前一位（紧贴主角前方挡刀）；
  - `InsertBehindHero`：插入己方主角当前下标后一位（受主角保护）；
  - `PushBack`：压入队尾`Pos N`。
- **`OverflowPolicy`（单方存活达上限5单位再次触发召唤时的转化策略）**：
  - `MergeStrongest`：不新增单位，将新召唤物最终`60%`攻击与`60%`最大生命永久叠加到己方存活同名/最强召唤物身上并回复其`30%`最大生命（单单位上限融合`5`层，超`5`层后自动回退为`ShieldHero`）；
  - `ShieldHero`：将新召唤物最终`80%`最大生命直接转化为己方主角护盾；
  - `ExplodeEnemy`：不占用槽位，立即按自身`TargetPolicy`对敌方造成`120%`自身攻击力直伤（若配表含`DeathSkillTag`则同步触发其亡语效果一次）。
- **`TargetPolicy`（寻靶策略，须在`Server/internal/battle/rules.go`补充注册`TargetSnipeBack`）**：
  - `FrontFirst`（默认，仅敌方`Pos 0`）、`SweepAll`（敌方全部存活单位）、`Pierce`（命中`Pos 0`并按`PierceRatioBps`穿透波及次位；若敌方仅1单位则无二次溅射）、`LockHero`（无视堆栈直锁敌方主角）、`SnipeBack`（直锁敌方队尾`Pos Last`存活单位）、`LowestHp`（锁定敌方当前生命值最低存活单位）。

### 0.2 召唤物与常驻灵宠的精确属性合成公式

为避免“主角成长×星级倍率”双重指数爆炸，Phase 2统一采用**基础值吃星级缩放、继承值吃主角实时属性、万兽道体吃最终乘区**的三段确定性公式：

```text
ScaleFactor         = SkillScaleBps / 10000.0   (Lv1=1.0, Lv2=1.5, Lv3=2.2；无星级来源固定1.0)
FinalAttack         = floor(BaseAttack  * ScaleFactor + OwnerAttack  * InheritAtkBps / 10000.0)
FinalDefense        = floor((BaseDefense * ScaleFactor + OwnerDefense * InheritDefBps / 10000.0) * (1.0 + DaoBodySummonDefBonusBps / 10000.0))
FinalMaxHP          = floor((BaseMaxHP   * ScaleFactor + OwnerMaxHP   * InheritHpBps  / 10000.0) * (1.0 + DaoBodySummonHpBonusBps  / 10000.0))
FinalSpeed          = max(60.0, floor(BaseSpeed + OwnerSpeed * SpeedRatioBps / 10000.0))
```

- **速度不乘星级倍率**：防止Lv3灵宠/召唤物在速度路程队列中无限套圈。
- **反击与能源边界**：仅`bAllowCounter = True`的护卫单位与主角允许触发反击；场内召唤物无独立能量条（`MaxEnergy = 0`），不放大招；**常驻灵宠不额外挂普攻**，严格沿用现网`ActionIntervalRounds`间隔施放其特色`ActiveTrickTag`，仅升级为拥有独立血条、参与堆栈承伤与阵亡退场（阵亡后本场不再出手，下回合备战满血复活）。
- **防递归硬红线**：
  1. 任意`DeathSkillTag`与`OverflowPolicy`结算内**严禁再次调用`SummonUnit`**；
  2. 全局连锁深度`MaxChainDepth = 8`，单次事件链触发达上限立即熔断。

---

## 表1：新增`DT_Summon_Import.csv`（8种召唤物完整定义）

> 精确对齐T-022美术图集`T_SummonAtlas_2048.png`槽位`0~7`（`VisualTemplateIndex`一一对应）。

### 1.1 CSV列头定义

```csv
Name,SummonTag,SummonID,DisplayName,VisualTemplateIndex,DefaultSpawnPlacement,DefaultOverflowPolicy,BaseAttack,BaseDefense,BaseMaxHP,BaseSpeed,InheritAtkBps,InheritDefBps,InheritHpBps,SpeedRatioBps,TargetPolicy,bAllowCounter,BaseCounterBps,BaseCritBps,BaseLifeStealBps,NormalTrickTag,DeathSkillTag,Description
```

### 1.2 8种召唤物逐行数值规格

| VisualIndex | SummonTag / ID | 中文名 | 入位 / 溢出策略 | 基础攻 / 防 / 血 / 速 | 继承攻 / 防 / 血 / 速万分比 | TargetPolicy / 反击 / 特殊基础六维 | 普攻与亡语引用（见表3.4） | 战术定位 |
| :---: | --- | --- | --- | --- | --- | --- | --- | --- |
| `0` | `Unit.Summon.GuardPuppet` / `40001` | 护卫灵傀 | `PushFront` / `MergeStrongest` | `450 / 320 / 1400 / 40` | `3000 / 6500 / 2600 / 7000` | `FrontFirst` / `False` / 无 | 普攻：`Battle.Trick.Summon.GuardHit`；亡语：`Battle.Trick.SummonDeath.GuardShield` | 铁壁挡刀与融合主力（满员融合越打越厚） |
| `1` | `Unit.Summon.JadeSword` / `40002` | 青玉剑影 | `InsertBehindHero` / `ExplodeEnemy` | `780 / 120 / 750 / 80` | `5200 / 2500 / 1400 / 10000` | `FrontFirst` / `False` / `Combo=2000` | 普攻：`Battle.Trick.Summon.JadeSlash`；亡语：空 | 高速连击协战，藏于主角身后持续切前排 |
| `2` | `Unit.Summon.EmberImp` / `40003` | 业火灵童 | `PushFront` / `ExplodeEnemy` | `520 / 60 / 650 / 60` | `3800 / 1500 / 1200 / 8500` | `FrontFirst` / `False` / 无 | 普攻：`Battle.Trick.Summon.EmberTouch`；亡语：`Battle.Trick.SummonDeath.EmberBlast` | 脆皮献祭炮灰，专职吃1击亡语挂灼烧与溢灵爆破 |
| `3` | `Unit.Summon.IronShield` / `40004` | 玄铁盾卫 | `InsertBeforeHero` / `ShieldHero` | `400 / 480 / 1800 / 20` | `2500 / 8500 / 3000 / 6000` | `FrontFirst` / `True` / `Counter=2500` | 普攻：`Battle.Trick.Summon.IronBash`；亡语：`Battle.Trick.SummonDeath.IronWard` | 高防带反击贴身护卫，阵亡给主角加防 |
| `4` | `Unit.Summon.SoulSoldier` / `40005` | 噬魂符兵 | `InsertBeforeHero` / `MergeStrongest` | `680 / 200 / 1050 / 50` | `4500 / 4000 / 1800 / 8500` | `Pierce` / `False` / 无 | 普攻：`Battle.Trick.Summon.SoulPierce`；亡语：`Battle.Trick.SummonDeath.SoulBreak` | 穿刺破前排并削弱护甲，克制高甲铁壁阵 |
| `5` | `Unit.Summon.SpiritAvatar` / `40006` | 聚灵法相 | `PushBack` / `ShieldHero` | `320 / 180 / 1100 / 60` | `2000 / 3500 / 1800 / 8000` | `FrontFirst` / `False` / 无 | 普攻：`Battle.Trick.Summon.SpiritPulse`；亡语：`Battle.Trick.SummonDeath.SpiritGift` | 队尾充能/治疗光环引擎，阵亡遗赠主角1800能量 |
| `6` | `Unit.Summon.ThunderBlade` / `40007` | 雷霆剑灵 | `InsertBehindHero` / `ExplodeEnemy` | `850 / 100 / 700 / 100` | `5500 / 2000 / 1200 / 11000` | `LowestHp` / `False` / `Crit=2500` | 普攻：`Battle.Trick.Summon.ThunderStrike`；亡语：`Battle.Trick.SummonDeath.ThunderArc` | 高爆残血收割剑灵，亡语直劈敌方主角（`LockHero`） |
| `7` | `Unit.Summon.BloodGolem` / `40008` | 血煞骨傀 | `PushFront` / `MergeStrongest` | `550 / 160 / 2200 / 30` | `3200 / 3000 / 3600 / 6500` | `FrontFirst` / `True` / `Counter=1500,LifeSteal=2000` | 普攻：`Battle.Trick.Summon.BloodDrain`；亡语：`Battle.Trick.SummonDeath.BloodFeed` | 高血吸血肉盾，完美放大炼傀按最大生命爆破收益 |

> 数值验证（以Turn 1主角`Attack=2400, Def=860, MaxHP=12000, Speed=320`为基准）：`护卫灵傀`Lv1为`4520血/879防/1170攻`（吃2下普攻）；`业火灵童`Lv1为`2090血`（正好1击阵亡触发亡语）；`血煞骨傀`Lv1为`6520血`（重装前排）。

---

## 表2：`DT_Pet_Import.csv` Phase 2 独立可战死属性增补（12只灵宠逐一标定）

> 完整保留现有15列（含T-013A已落盘的`VisualScale`与给主人的常驻`BonusAttack/Defense/MaxHP`），在表尾追加以下11列。常驻灵宠不设独立普攻，仍按`ActionIntervalRounds`执行`ActiveTrickTag`，战中阵亡则退场并触发可选`DeathSkillTag`，下回合备战期满血复活。

### 2.1 新增列头定义

```csv
DefaultSpawnPlacement,BattleBaseAttack,BattleBaseDefense,BattleBaseMaxHP,BattleBaseSpeed,InheritAtkBps,InheritDefBps,InheritHpBps,SpeedRatioBps,bAllowCounter,DeathSkillTag
```

### 2.2 12只灵宠逐行增补规格

| PetTag / 中文名 | 品阶 / 既有VisualScale | 默认入位`DefaultSpawnPlacement` | 独立基础攻/防/血/速 | 继承攻/防/血/速万分比 | `bAllowCounter` | `DeathSkillTag`（退场亡语，表3.4定义） | 战场定位 |
| --- | :---: | --- | --- | --- | :---: | --- | --- |
| `Unit.Pet.111001` 灵狐 | T1 / `1.20` | `InsertBehindHero` | `300 / 140 / 1200 / 60` | `3000 / 3500 / 1800 / 8500` | `False` | 空 | 后排加攻辅助，需主角在前掩护 |
| `Unit.Pet.111003` 山猿 | T1 / `1.35` | `PushFront` | `360 / 280 / 2000 / 30` | `2800 / 6000 / 2800 / 7000` | `True` | `Battle.Trick.PetDeath.GuardShield12` | T1前排肉盾控场，阵亡给主角12%护盾 |
| `Unit.Pet.112002` 封豨 | T2 / `1.15` | `PushFront` | `480 / 360 / 2400 / 30` | `3200 / 6800 / 3200 / 7000` | `True` | `Battle.Trick.PetDeath.WeakenFront` | T2降攻重坦，阵亡削弱敌方`Pos 0` 15%攻击2回合 |
| `Unit.Pet.112005` 蜂翁 | T2 / `1.30` | `InsertBehindHero` | `420 / 140 / 1350 / 90` | `3500 / 3000 / 1800 / 9500` | `False` | 空 | 每回合高频轻击脆皮蜂，站主角身后安全输出 |
| `Unit.Pet.113001` 白泽 | T3 / `1.10` | `InsertBehindHero` | `520 / 240 / 1800 / 60` | `3800 / 4500 / 2200 / 8500` | `False` | 空 | 中排暴击光环兽，受主角保护 |
| `Unit.Pet.113006` 狌狌 | T3 / `0.95` | `PushBack` | `400 / 220 / 1700 / 70` | `2500 / 4000 / 2200 / 9000` | `False` | `Battle.Trick.PetDeath.HealHero10` | 队尾治疗加速奶宠，阵亡为主角回血10% |
| `Unit.Pet.114001` 应龙 | T4 / `0.75` | `PushBack` | `780 / 260 / 2100 / 50` | `5000 / 4500 / 2400 / 8000` | `False` | 空 | 队尾5回合蓄力核弹，需全队死保到第5回合发炮 |
| `Unit.Pet.114004` 九尾狐 | T4 / `0.75` | `InsertBehindHero` | `640 / 200 / 1850 / 80` | `4500 / 3800 / 2000 / 9500` | `False` | 空 | 绕后狙击破甲狐，避开前排炮火 |
| `Unit.Pet.115001` 青龙 | T5 / `0.72` | `InsertBehindHero` | `720 / 280 / 2400 / 80` | `4800 / 5000 / 2600 / 9500` | `False` | 空 | 每回合叠暴神兽核，越存活收益越高 |
| `Unit.Pet.115003` 朱雀 | T5 / `0.68` | `InsertBehindHero` | `740 / 260 / 2300 / 85` | `4800 / 4500 / 2500 / 9500` | `False` | `Battle.Trick.PetDeath.PhoenixBurn` | 清场火凤，阵亡对敌方全体挂2回合30%攻击灼烧 |
| `Unit.Pet.115009` 玄青螳 | T5 / `0.70` | `InsertBeforeHero` | `620 / 420 / 2900 / 50` | `4000 / 7200 / 3400 / 8000` | `True` | 空 | 贴身战虫副坦，站主角身前抗压叠击晕 |
| `Unit.Pet.115010` 苍蝮龙 | T5 / `0.62` | `PushFront` | `580 / 520 / 3200 / 35` | `3800 / 8500 / 3800 / 7000` | `True` | `Battle.Trick.PetDeath.DragonAegis` | T5终极龙坦，阵亡给主角20%护盾与+15%防御2回合 |

---

## 表3：`DT_Trick_Import.csv` `TargetPolicy`逐行标定与Phase 2新增技能

> 在`DT_Trick_Import.csv`末尾追加2列：`TargetPolicy`（缺省`FrontFirst`）、`PierceRatioBps`（仅`TargetPolicy=Pierce`生效，默认`5000`表示50%穿透）。严格遵守**“日常普攻与绝大多数招式保持`FrontFirst`，仅极少数主题招式破例”**原则：现有12门主动大招中仅4门破例，12门灵宠技中仅2门高阶神兽破例。

### 3.1 基础技与现有12门主动大招逐行标定

| TrickTag | 中文名 | ShopTier | `TargetPolicy` | `PierceRatioBps` | Phase 2数值校准与破例说明 |
| --- | --- | :---: | --- | :---: | --- |
| `Battle.Trick.Normal.Default` | 普攻 | 0 | `FrontFirst` | 0 | 严禁破例 |
| `Battle.Trick.Counter.Default` | 反击 | 0 | `FrontFirst` | 0 | 严禁破例 |
| `Battle.Trick.Death.Default` | 身陨 | 0 | `FrontFirst` | 0 | 无目标 |
| `Battle.Trick.Active.ZhanXian` | 斩仙剑诀 | 4 | **`LockHero`** | 0 | **破例#1（招牌斩首）**：无视前排直切敌方主角，保持`150%~250%`已损血动态倍率+灼烧 |
| `Battle.Trick.Active.QingLian` | 青莲断岳剑诀 | 3 | `FrontFirst` | 0 | 保持240%高倍率单点击碎前排防御25% |
| `Battle.Trick.Active.ShenLei` | 九霄神雷诀 | 4 | `FrontFirst` | 0 | 保持200%直伤+眩晕敌方最前单位1次出手 |
| `Battle.Trick.Active.LiHuo` | 离火焚天真诀 | 3 | **`SweepAll`** | 0 | **破例#2（AOE清场）**：命中敌方全体并挂灼烧；直伤由`15000`校准为**`10500`（105%）**，灼烧由`4500`校准为**`3500`（35%×3回合）**防全屏爆表 |
| `Battle.Trick.Active.YuFeng` | 太清御风心经 | 1 | `FrontFirst` | 0 | 保持160%直伤+自身提速30% |
| `Battle.Trick.Active.JingShi` | 青莲净世障 | 2 | `FrontFirst` | 0 | 自身护盾+回血+加防，不破例 |
| `Battle.Trick.Active.XuanBing` | 玄冰封魂印 | 2 | `FrontFirst` | 0 | 保持180%直伤+削弱敌方最前单位速度与攻击 |
| `Battle.Trick.Active.ShiXue` | 血海噬魂斩 | 1 | `FrontFirst` | 0 | 保持190%直伤+自身回血12% |
| `Battle.Trick.Active.PoJun` | 破军星陨击 | 3 | **`Pierce`** | **`5000`** | **破例#3（破阵穿刺）**：主目标180%（眩晕+100%），50%伤害穿透波及敌方次位单位 |
| `Battle.Trick.Active.WanJian` | 万剑归宗诀 | 2 | `FrontFirst` | 0 | 保持Phase 1校准的170%直伤+2000暴击+3000爆伤 |
| `Battle.Trick.Active.TunTian` | 吞天噬灵诀 | 1 | **`LockHero`** | 0 | **破例#4（功能锁主）**：从属无能量条，抽能技必须锁主角才不落空；直伤由`16000`校准为**`13000`（130%）**，稳定抽敌首3000能量 |
| `Battle.Trick.Active.TaiXu` | 太虚混元道典 | 4 | `FrontFirst` | 0 | 保持220%直伤+全面提自身20%攻防速 |

> 注：装备`DaoBody.JueYing`（绝影剑尊）时，其道体特性在战中动态将主角当前装配的主动大招寻靶策略覆写为`LockHero`。

### 3.2 现有12门灵宠技逐行标定

| TrickTag | 灵宠名 | `TargetPolicy` | Phase 2数值校准与破例说明 |
| --- | --- | --- | --- |
| `Battle.Trick.Pet.111001` ~ `114001`（共7只：灵狐/山猿/封豨/蜂翁/白泽/狌狌/应龙） | 灵狐等7宠 | `FrontFirst` | 全部严格打最前（含`应龙350%`核弹，允许对手用前排护卫/炮灰挡炮制造极致堆栈博弈） |
| `Battle.Trick.Pet.114004` | 九尾狐 | **`SnipeBack`** | **灵宠破例#1（绕后破核）**：直击敌方队尾（`Pos Last`）造成100%伤害并削防40%持续1回合，专克队尾`应龙`/`聚灵法相` |
| `Battle.Trick.Pet.115001` | 青龙 | `FrontFirst` | 保持60%伤+叠800暴击（最多5层） |
| `Battle.Trick.Pet.115003` | 朱雀 | **`SweepAll`** | **灵宠破例#2（神兽清场）**：直伤由`12000`校准为**`8500`（85%）**（眩晕目标额外`+4000`）；眩晕控制仅作用于敌方`Pos 0`主目标，严禁群体硬控 |
| `Battle.Trick.Pet.115009` | 玄青螳·噬金虫 | `FrontFirst` | 保持Phase 1校准的120%伤+每层700击晕（上限3层） |
| `Battle.Trick.Pet.115010` | 苍蝮龙·土甲龙 | `FrontFirst` | 保持210%重击+给主人加攻10% |

### 3.3 新增2门Phase 2标志性召唤大招（进商店`ActiveUlt`池）

| TrickTag / SkillID | 中文名 | ShopTier | EnergyCost | `TargetPolicy` | 特效配置 | `AtomicEffects`核心定义 |
| --- | --- | :---: | :---: | --- | --- | --- |
| `Battle.Trick.Active.WanLing` / `10113` | 万灵护法诀 | 2 | 10000 | `FrontFirst` | `Cast:BlueArray` | 1）`SummonUnit(SummonTag=Unit.Summon.GuardPuppet, Count=2, Placement=InsertBeforeHero, Overflow=MergeStrongest)`；2）`AddShield(bAffectEnemySide=False, AffectAllAllies=True, ScaleStat=SelfMaxHp, MultiplierBps=1000)`（在主角身前连召2只护卫灵傀，满员自动融合，并为己方全体套10%最大生命护盾） |
| `Battle.Trick.Active.YeHuoJi` / `10114` | 业火焚灵阵 | 4 | 10000 | **`SweepAll`** | `Cast:RedArray`, `Hit:FireHit` | 1）`DirectDamage(ScaleStat=Attack, MultiplierBps=9500)`（全屏95%直伤）；2）`SummonUnit(SummonTag=Unit.Summon.EmberImp, Count=2, Placement=PushFront, Overflow=ExplodeEnemy)`（在队首连召2只业火灵童，满员立刻触发溢灵爆破连炸！） |

### 3.4 召唤物普攻与亡语、灵宠亡语子表（写入`DT_Trick_Import.csv`，`ShopTier=0`）

| SkillTag / SkillID | Category | `TargetPolicy` | `PierceRatioBps` | `AtomicEffects`精确规格 |
| --- | --- | --- | :---: | --- |
| `Battle.Trick.Summon.GuardHit` / `41001` | `NormalAttack` | `FrontFirst` | 0 | `DirectDamage(ScaleStat=Attack, MultiplierBps=10000)` |
| `Battle.Trick.Summon.JadeSlash` / `41002` | `NormalAttack` | `FrontFirst` | 0 | `DirectDamage(ScaleStat=Attack, MultiplierBps=10500)` |
| `Battle.Trick.Summon.EmberTouch` / `41003` | `NormalAttack` | `FrontFirst` | 0 | `DirectDamage(Attack, 8000)` + `ApplyDot(BuffId=9203, StateTag=Battle.State.Burn, ScaleStat=Attack, MultiplierBps=2500, Duration=2, MaxStacks=3, TickTiming=RoundStart, DotKind=Damage)` |
| `Battle.Trick.Summon.IronBash` / `41004` | `NormalAttack` | `FrontFirst` | 0 | `DirectDamage(Attack, 9000)` + `AddShield(bAffectEnemySide=False, ScaleStat=SelfMaxHp, MultiplierBps=1200)` |
| `Battle.Trick.Summon.SoulPierce` / `41005` | `NormalAttack` | `Pierce` | `4000` | `DirectDamage(Attack, 9500)` + `ApplyStatBuff(BuffId=7221, StatTag=Battle.Stat.Defense, ModifierOp=AddPercentBps, Magnitude=-1500, Duration=2, TickTiming=RoundStart)` |
| `Battle.Trick.Summon.SpiritPulse` / `41006` | `NormalAttack` | `FrontFirst` | 0 | `DirectDamage(Attack, 6000)` + `ModifyEnergy(bAffectEnemySide=False, TargetHero=True, FlatValue=1000)` + `Heal(bAffectEnemySide=False, TargetHero=True, ScaleStat=TargetMaxHp, MultiplierBps=400)` |
| `Battle.Trick.Summon.ThunderStrike` / `41007` | `NormalAttack` | `LowestHp` | 0 | `DirectDamage(Attack, 11000)` |
| `Battle.Trick.Summon.BloodDrain` / `41008` | `NormalAttack` | `FrontFirst` | 0 | `DirectDamage(Attack, 9500)`（吸血由单位自带`BaseLifeStealBps=2000`结算） |
| `Battle.Trick.SummonDeath.GuardShield` / `42001` | `PassiveTrigger` | `FrontFirst` | 0 | `AddShield(bAffectEnemySide=False, TargetHero=True, ScaleStat=SelfMaxHp, MultiplierBps=2500)` |
| `Battle.Trick.SummonDeath.EmberBlast` / `42002` | `PassiveTrigger` | `FrontFirst` | 0 | `DirectDamage(ScaleStat=SelfMaxHp, MultiplierBps=4000, CanCrit=False, IgnoreDodge=True)` + `ApplyDot(BuffId=9203, Burn, Attack, 3000, Duration=2, MaxStacks=3)` |
| `Battle.Trick.SummonDeath.IronWard` / `42003` | `PassiveTrigger` | `FrontFirst` | 0 | `ApplyStatBuff(bAffectEnemySide=False, TargetHero=True, BuffId=7222, StatTag=Battle.Stat.Defense, ModifierOp=AddPercentBps, Magnitude=1500, Duration=2, TickTiming=RoundStart)` |
| `Battle.Trick.SummonDeath.SoulBreak` / `42004` | `PassiveTrigger` | `FrontFirst` | 0 | `ApplyStatBuff(BuffId=7223, StatTag=Battle.Stat.Defense, ModifierOp=AddPercentBps, Magnitude=-2000, Duration=2, TickTiming=RoundStart)` |
| `Battle.Trick.SummonDeath.SpiritGift` / `42005` | `PassiveTrigger` | `FrontFirst` | 0 | `ModifyEnergy(bAffectEnemySide=False, TargetHero=True, FlatValue=1800)` |
| `Battle.Trick.SummonDeath.ThunderArc` / `42006` | `PassiveTrigger` | `LockHero` | 0 | `DirectDamage(ScaleStat=Attack, MultiplierBps=8000, CanCrit=True, IgnoreDodge=True)` |
| `Battle.Trick.SummonDeath.BloodFeed` / `42007` | `PassiveTrigger` | `FrontFirst` | 0 | `Heal(bAffectEnemySide=False, TargetHero=True, ScaleStat=SelfMaxHp, MultiplierBps=2500)` + `ApplyStatBuff(bAffectEnemySide=False, TargetHero=True, BuffId=7224, StatTag=Battle.Stat.Attack, ModifierOp=AddPercentBps, Magnitude=1000, Duration=2, TickTiming=RoundStart)` |
| `Battle.Trick.PetDeath.GuardShield12` / `42101` | `PassiveTrigger` | `FrontFirst` | 0 | `AddShield(bAffectEnemySide=False, TargetHero=True, ScaleStat=TargetMaxHp, MultiplierBps=1200)` |
| `Battle.Trick.PetDeath.WeakenFront` / `42102` | `PassiveTrigger` | `FrontFirst` | 0 | `ApplyStatBuff(BuffId=7225, StatTag=Battle.Stat.Attack, ModifierOp=AddPercentBps, Magnitude=-1500, Duration=2, TickTiming=RoundStart)` |
| `Battle.Trick.PetDeath.HealHero10` / `42103` | `PassiveTrigger` | `FrontFirst` | 0 | `Heal(bAffectEnemySide=False, TargetHero=True, ScaleStat=TargetMaxHp, MultiplierBps=1000)` |
| `Battle.Trick.PetDeath.PhoenixBurn` / `42104` | `PassiveTrigger` | `SweepAll` | 0 | `ApplyDot(BuffId=9204, Burn, ScaleStat=OwnerAttack, MultiplierBps=3000, Duration=2, MaxStacks=3, TickTiming=RoundStart)` |
| `Battle.Trick.PetDeath.DragonAegis` / `42105` | `PassiveTrigger` | `FrontFirst` | 0 | `AddShield(bAffectEnemySide=False, TargetHero=True, ScaleStat=TargetMaxHp, MultiplierBps=2000)` + `ApplyStatBuff(bAffectEnemySide=False, TargetHero=True, BuffId=7226, StatTag=Battle.Stat.Defense, ModifierOp=AddPercentBps, Magnitude=1500, Duration=2, TickTiming=RoundStart)` |
| `Battle.Trick.DaoBody.WanShouSummon` / `42201` | `PassiveTrigger` | `FrontFirst` | 0 | 万兽道体专用回合技（`CooldownRounds=2`，第1/3/5...回合触发）：`SummonUnit(SummonTag=Unit.Summon.GuardPuppet, Count=1, Placement=PushFront, Overflow=MergeStrongest)` |

---

## 表4：`DT_Occultism_Import.csv` Phase 2 新增10门召唤/亡语/献祭/溢灵秘术

> ID号段统一采用`141001 ~ 145001`（Tag前缀`Battle.Occultism.Summon.*`），与既有`121001~125026`、`131001~134001`零冲突。全部配齐单回合/整场触发上限并受`MaxChainDepth = 8`保护；`IconPath`直接复用既有`Art/icons/occultisms/`磁盘已存在的同阶图标，保证零空白裂图。需在战斗事件总线新增3个标准触发时机：`OnAllyDied`、`OnOverflow`、`OnAllyCrit`。

| OccultismTag / SkillID | 中文名 | Quality (Tier) | TriggerTiming | 冷却 / 硬上限（防死循环） | 核心`AtomicEffects`规格 | 复用图标`IconPath` |
| --- | --- | :---: | --- | --- | --- | --- |
| `Battle.Occultism.Summon.141001` / `141001` | 灵傀阵图 | 1 | `OnBattleStart` | `Cooldown=0`, `MaxTrigger=1` | `SummonUnit(Unit.Summon.GuardPuppet, Count=1, PushFront, MergeStrongest)`（开战立即在队首召1只护卫灵傀挡刀） | `Art/icons/occultisms/121001.png` |
| `Battle.Occultism.Summon.141002` / `141002` | 焚童符箓 | 1 | `OnRoundStart` | `Cooldown=2`, `MaxTrigger=6` | 每2回合在队首（`PushFront`）召唤1只`Unit.Summon.EmberImp`（业火灵童，满员`ExplodeEnemy`） | `Art/icons/occultisms/121004.png` |
| `Battle.Occultism.Summon.142001` / `142001` | 玄铁护主诀 | 2 | `OnDamaged` | `MaxPerRound=1`, `MaxTrigger=4` | 主角受击时在主角身前（`InsertBeforeHero`）召唤1只`Unit.Summon.IronShield`（玄铁盾卫，满员`ShieldHero`） | `Art/icons/occultisms/122001.png` |
| `Battle.Occultism.Summon.142002` / `142002` | 御剑分影术 | 2 | `OnCrit` | `MaxPerRound=1`, `MaxTrigger=4` | 主角暴击时在主角身后（`InsertBehindHero`）召唤1只`Unit.Summon.JadeSword`（青玉剑影，满员`ExplodeEnemy`） | `Art/icons/occultisms/122005.png` |
| `Battle.Occultism.Summon.142003` / `142003` | 聚灵莲台 | 2 | `OnBattleStart` | `Cooldown=0`, `MaxTrigger=1` | 开战在队尾（`PushBack`）召唤1只`Unit.Summon.SpiritAvatar`（聚灵法相）并为主角回复`1500`初始能量 | `Art/icons/occultisms/122008.png` |
| `Battle.Occultism.Summon.143001` / `143001` | 英灵遗志 | 3 | `OnAllyDied` | `MaxPerRound=2`, `MaxTrigger=8` | 己方任意从属阵亡时，主角永久（本场）`Attack +10%`（上限5层）并回复`1000`能量（不触发二次召唤） | `Art/icons/occultisms/123003.png` |
| `Battle.Occultism.Summon.143002` / `143002` | 破甲符阵 | 3 | `OnRoundStart` | `Cooldown=3`, `MaxTrigger=4` | 每3回合在主角身前（`InsertBeforeHero`）召唤1只`Unit.Summon.SoulSoldier`（噬魂符兵，穿刺破甲） | `Art/icons/occultisms/123005.png` |
| `Battle.Occultism.Summon.144001` / `144001` | 溢灵天爆诀 | 4 | `OnOverflow` | `MaxPerRound=2`, `MaxTrigger=8` | 己方触发满员溢出时，立即向敌方全体（`SweepAll`）造成`主角Attack×55%`直伤并治疗己方全体从属`15%`最大生命 | `Art/icons/occultisms/124005.png` |
| `Battle.Occultism.Summon.144002` / `144002` | 血煞招魂幡 | 4 | `OnHpBelowThreshold` | `Threshold=0.65`, `MaxTrigger=1` | 主角气血首次低于65%时，在队首（`PushFront`）连召2只`Unit.Summon.BloodGolem`（血煞骨傀）并回复主角`10%`最大生命 | `Art/icons/occultisms/124001.png` |
| `Battle.Occultism.Summon.145001` / `145001` | 九霄剑阵 | 5 | `OnBattleStart` | `Cooldown=0`, `MaxTrigger=1` | 开战在主角身后（`InsertBehindHero`）召唤1只`Unit.Summon.ThunderBlade`（雷霆剑灵），同时赋予主角本场常驻光环：己方全体从属暴击`+1500 bps`、暴伤`+2500 bps` | `Art/icons/occultisms/125003.png` |

> 星级缩放说明：上述召唤秘术升星（Lv2=150%、Lv3=220%）通过`SkillScaleBps`传递给`SummonUnit`中的`ScaleFactor`，放大所召单位的`BaseAttack/BaseDefense/BaseMaxHP`（不增加单次召唤数量，确保不因升星导致满编刷屏失控）。

---

## 表5：4大道体Phase 2完整参数与平衡修正（`DT_DaoBody_Import.csv`）

> 针对Phase 1 20局实测标定结论（`炼傀魔尊`80%偏强、`万兽真君`20%偏弱、`绝影剑尊`50%、`无垢剑体`50%），在激活Phase 2五单位规则的同时完成精准平衡再校准。

### 5.1 新增`DaoBodyDerivedRules` JSON扩展字段（同步增补至`rows.go`与`derived.go`）

- `summon_hp_bonus_per_defense_bps`（每1点防御增加召唤物/灵宠最终生命万分比，万兽填`4.0`即每100防`+4%`）
- `summon_hp_bonus_cap_bps`（上限，万兽填`16000`即`+160%`）
- `summon_def_bonus_per_defense_bps`（每1点防御增加召唤物/灵宠最终防御万分比，万兽填`5.0`即每100防`+5%`）
- `summon_def_bonus_cap_bps`（上限，万兽填`20000`即`+200%`）
- `ult_target_policy_override`（主动大招寻靶策略覆写，绝影填`"LockHero"`）
- `first_turn_speed_lead_energy`（开战若速度高于敌方主角获得的初始能量，绝影填`1500`）
- `ally_death_aoe_max_hp_bps`（己方从属阵亡或溢出时全屏伤害占该单位最大生命万分比，炼傀填`2200`）
- `ally_death_hero_energy_gain`（己方从属阵亡或溢出时为主角回复能量，炼傀填`1000`）
- `ally_death_max_triggers_per_round`（每回合最大触发次数，炼傀填`3`防单回合连放大招）

### 5.2 4大道体Phase 2精确行规格

| DaoBodyTag | 中文名 | `MaxUnitsOverride` / `bForbidSummon` | `OnRoundStartSkillTag` | `DerivedRulesJson`精确值 | `PenaltiesJson`精确值 | 针对Phase 1标定的平衡修正说明 |
| --- | --- | :---: | --- | --- | --- | --- |
| `DaoBody.WanShou` | 万兽真君 | `0`（用全局5） / `False` | `Battle.Trick.DaoBody.WanShouSummon` | `{"pet_damage_per_defense_bps":3.5,"pet_damage_cap_bps":14000,"round_shield_defense_pct":1.2,"summon_hp_bonus_per_defense_bps":4.0,"summon_hp_bonus_cap_bps":16000,"summon_def_bonus_per_defense_bps":5.0,"summon_def_bonus_cap_bps":20000}` | `{"attack_penalty_bps":-1800}` | **加强修正**：攻击惩罚由`-2500`回调至`-1800`，补齐第1/3/5...回合自动`PushFront`召护卫灵傀与防转召唤血防乘区，预期胜率由20%拉回45%~55% |
| `DaoBody.JueYing` | 绝影剑尊 | **`3`** / `False` | 空 | `{"crit_per_speed_bps":25,"crit_cap_bps":6000,"crit_overflow_ratio":1.5,"crit_damage_cap_bps":12000,"ult_target_policy_override":"LockHero","first_turn_speed_lead_energy":1500}` | `{"max_hp_penalty_bps":-1500}` | **保持基准+斩首兑现**：Phase 1已稳居50%；Phase 2压单方上限至3单位并赋予所有大招`LockHero`斩首+先手1500初始能量，专克龟缩堆栈流 |
| `DaoBody.LianKui` | 炼傀魔尊 | `0`（用全局5） / `False` | 空 | `{"dot_per_max_hp_bps":0.75,"dot_cap_bps":10000,"big_hit_energy_gain":400,"ally_death_aoe_max_hp_bps":2200,"ally_death_hero_energy_gain":1000,"ally_death_max_triggers_per_round":3}` | `{"heal_bonus_override":-4000,"dodge_override":0}` | **精准削弱纯DoT+转向献祭**：Phase 1胜率80%源于`+180% DoT`+高频回能无脑叠血；现将DoT斜率由`1.2`降至`0.75`、上限由`18000`压至`10000`、受击回能由`600`降至`400`，把强度转移至必须经营业火灵童/血煞骨傀的亡语溢灵爆破（每回合限3次），预期回归48%~55% |
| `DaoBody.WuGou` | 无垢剑体 | `0` / **`True`** | 空 | `{"final_damage_per_empty_slot_bps":1200,"final_reduction_per_empty_slot_bps":900,"counter_per_defense_bps":1.8,"counter_cap_bps":5000,"counter_defense_damage_bps":7500}` | `{}` | **保持基准+动态空槽暴走**：Phase 1稳居50%；Phase 2空槽数按战中实时`5 - AliveUnits`计算（若携前排宠挡刀，灵宠阵亡退场瞬间主角立刻跃升4空位满额孤狼乘区反杀） |

---

## 6. 衔接与验收要求（供T-023落盘与Phase 2批量标定）

1. **T-023程序落盘检查点**：
   - 核对`DT_Summon_Import.csv`8行的`VisualTemplateIndex`严格为`0..7`，与`T_SummonAtlas_2048.png`一一对应；
   - 核对`DT_Summon_Import.csv`与`DT_Pet_Import.csv`引用的全部`NormalTrickTag`/`DeathSkillTag`及万兽道体`OnRoundStartSkillTag`均存在于`DT_Trick_Import.csv`；
   - 在`Server/internal/battle/rules.go`补充注册`TargetSnipeBack = "SnipeBack"`，并把默认`MaxUnitsPerTeam`切换为`5`（Phase 1历史golden test如依赖旧4单位行为可在对应测试用例显式传`Rules{MaxUnitsPerTeam:4}`或更新基线）。
2. **Phase 2 标定验收门槛**：
   - 运行Phase 2 Go批量模拟（覆盖4大道体×各20局含召唤/亡语/溢灵/斩首构筑），验证4大道体胜率收敛至`40%~60%`区间，零死循环、零`MaxChainDepth`失控、双人镜像翻转`flip.go`对所有动态`Battle.Unit.*.Summon.*`100%对称一致。
