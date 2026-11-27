# Battle 战斗流程当前设计

## 职责与目录

- `ACleanSoftTissueScenarioBattle` 只保留玩法入口、战斗输入、最近结果，并订阅流程的结果委托。
- `UCleanSoftTissueBattleFlowComponent` 只负责三件事：行动队列存储、排程推进、战斗生命周期。无 Tick。
- `ACleanSoftTissueUnit` 默认持有 `UCleanSoftTissueAbilitySystemComponent`, 只作为跨玩法的 GE 属性叠加器与属性读取口; `UCleanSoftTissueBattleComponent` 只负责战斗属性, 阵营, 战斗技能句柄与行动接入; 初始行动由战斗组件入队; 单位之间的敌对关系统一存放在流程组件的 `BattleUnits`, 战斗组件不再缓存对手引用.
- `UCleanSoftTissueBattleGA` 提供基础标签, 阵营实例标签与统一结束出口; 是否续排由具体GA自己决定, 当前普攻GA在结束前按当前速度自行续排下一刀.
- 普通攻击由通用 `UCleanSoftTissueBattleAttackGA` 直接施加现有 DamageGE; 死亡 GA 执行即代表对面获胜, 并回传终局.
- 除玩法入口外, 战斗代码分为两层: 骨架层位于 `Gameplay/Battle/Framework`, 其下再分 `AbilitySystem` (GA基类, 属性集, 伤害计算与GE, 原生标签), `Component` (战斗组件), `Common` (战斗类型与阵营工具); 通用技能层位于 `Gameplay/Battle/Abilities` (普攻/死亡GA, 测试); 流程组件 `UCleanSoftTissueBattleFlowComponent` 直接位于 `Gameplay/Battle` 根目录.

## 行动队列

- 队列为 `TArray<FBattleActionQueueEntry>`，条目自带阵营、战斗单位与标签，不再用标签做 Key。
- 条目结构：`BattleTeam`（行动所属阵营）、`BattleUnit`（行动所属战斗单位）、`ActionTag`（本次行动的实例技能标签）、`RemainingTime`（剩余出手时间）、`ActionSpeed`（入队时的行动速度，立即出手记为 0）、`Sequence`（入队序号）。
- 同一单位可以同时排多条行动，去重规则为「同单位 + 同标签重复即拒绝」。
- 单位表为 `TMap<EBattleTeam, FBattleUnitGroup>`，按阵营分组，主角与宠物分槽存放；宠物槽本期为空。
- 只有 `RemainingTime` 参与排程运算；入队序号仅用于同剩余时间时决定先后。
- 取队首规则：剩余时间升序 → 入队序号升序，保证每场顺序完全可复现。
- 入队接口为 `AddActionQueue(BattleTeam, BattleUnit, ActionTag, bImmediately, ActionSpeed)`：阵营与战斗单位必须显式传入，且阵营必须与该实例标签自带阵营一致；`bImmediately` 为真时 `RemainingTime = 0` 且忽略速度；为假时 `RemainingTime = 一回合路程 / ActionSpeed`，速度换算收口在流程组件内。
- 初始行动由战斗单位在初始化完成时以当前速度入队；死亡行动以 `bImmediately = true` 入队。
- 每次行动推进的距离 = `RemainingTime × 条目 ActionSpeed`；速度在入队时固化进条目，排程推进不再回查战斗单位，也不判断单位是否存活。
- 执行前把其他条目的剩余时间减去本次行动的剩余时间，并累加 `CurrentDistance`。
- 推进后跨过回合边界时用 `while` 把 `CurrentRound` 推到当前路程所属回合，本次行动照常执行，不再挂起等外部驱动。
- 回合数超过 `MaxRound` 立即以 `Timeout` 结算，胜方为敌方。
- 行动结束由攻击GA按当前速度把下一次普攻重新入队（`一回合路程 / 速度`），再调 `BattleActionFinished`；流程组件不做续排，只负责驱动下一条行动。
- 条目所属单位未能执行当前行动标签时视为流程异常，立即以 `Error` 结算，避免战斗停摆。
- 选择和批量扣减均为 O(N)，当前 1v1 的 N 为 2，加入宠物后为 4；N 极小，数组线性扫描足够。

## GameplayTag 与技能配置

- 基础标签使用 `Character.Base.Normal` 与 `Character.Base.Dead`。
- 实例标签使用 `Myself.Character.Base.Normal/Dead` 与 `Enemy.Character.Base.Normal/Dead`。
- 战斗组件初始化时接收默认GA数组, 当前由流程组件直接提供普攻与死亡GA; 蓝图只配置, 不写逻辑.
- 战斗组件授予战斗技能时直接调宿主ASC原生 `GiveAbility`, 实例标签到 `FGameplayAbilitySpecHandle` 的映射由战斗组件自己维护, 基础ASC不再持有任何技能标签表.
- `ExecuteNextActionQueue` 只把 `ActionTag` 交给条目所属Unit (`ExecuteActionByTag`), 由该 Unit 上挂载的战斗组件通过委托回调 `TryActivateBattleAbilityByTag` 以O(1)查表并调ASC激活, 流程组件完全不接触ASC, 也天然避免同阵营主角与宠物共用同一实例标签时被一起触发.
- 行动结束由技能侧调 `BattleActionFinished` 回调: 流程组件校验标签与运行状态后清空当前行动状态, 再驱动下一次行动.

## 战斗起停与结果

- `TryStartBattle` 顺序固定为：销毁上一场残留单位 → 复位状态与队列 → 校验双方 → 生成并初始化战斗单位（单位自行入队）→ 校验队列 → 驱动战斗。顺序不能颠倒，否则会清掉新单位刚入队的行动。
- 生成分两步: 先为双方各生成固定阵营的Unit -> 再逐个初始化属性, 技能, 结算权与初始行动. 攻击目标不在组件内缓存, 由普攻GA在激活时向流程组件按对立阵营查询主角单位 (`GetTeamCharacter`), 因此流程组件的 `BattleUnits` 是全场单位关系的唯一真源.
- `TryStopBattle`：主动中断只在尚未结算时回传一次 `Aborted`。
- `ReturnBattleResult` 幂等，一场只广播一次；顺序为「组装结果 → 落盘终局回放 → 停流程并销毁单位 → 复位状态 → 广播委托」。
- 三个事件委托都由玩法层订阅：`OnBattleStarted`（无参，在初始化成功、驱动第一个行动之前广播）、`OnBattleRoundChanged`（当前回合, 回合上限，每次跨过回合边界广播一次）、`OnBattleResultReturned`（结算结果）。
- 流程组件通过 `OnBattleResultReturned` 通知 Scenario，Scenario 在 `OnEnter` 绑定、`OnExit` 解绑，依赖方向保持单向。
- 回合变更的回调里允许中止战斗，广播后必须立刻检查 `bBattleStart`，否则会拿已清空的队列继续推进。
- 死亡链: 属性集生命归零 -> `UCleanSoftTissueBattleComponent::HandleUnitDied` 把自身死亡标签以 `bImmediately = true` 入队 -> 下一次排程必然取到它 -> 死亡GA激活 -> 若该单位持有结算权则对面获胜 (我方死为 `Fail`, 敌方死为 `Success`), 结算权由初始化时的显式标记 `bTriggersBattleSettlementOnDeath` 决定 (主角 true, 灵宠 false), 不再按宿主类型判断.
- 死亡 GA 必须先 `EndAbility` 再调 `ReturnBattleResult`，结算会立即销毁双方战斗单位，不能让技能自己的执行栈还持有单位指针。
- 清理单位只 `Destroy()`，不调 `ClearAllAbilities()`：结算可能发生在技能自己的调用栈里，清空技能数组会让调用栈上的实例指针悬空；本战斗授予的技能由战斗组件在 `EndPlay` 时按句柄定向回收，同一 Unit 上其他玩法的技能不受影响。

## 保留扩展点与延期项

- 本期仅实现双方主角普通攻击与死亡，宠物单位生成与宠物技能尚未接入，`FBattleUnitGroup` 的宠物槽位保持为空。
- 通用基础标签到阵营实例标签的组合、技能 GA 数组和 Add/Remove 排程接口可供后续灵宠复用。
- `ACleanSoftTissueScenarioBattle` 的战斗输入目前没有写入入口，`BeginBattle` 会以空输入启动并按异常结算，写入接口留到下一任务。
- 不实现动画；后续异步表现完成后必须调用 `FinishBattleAction`，由同一流程组件恢复排程。
- 连击、反击、DOT/HoT、治疗、Buff/Debuff、能量和护盾不在本期范围内。
