# 全局领域术语表 (GLOSSARY)

> 记录时间: 2026-11-29. 读者: 人 + AI. 状态: 生效.
> 规则: 本文件是玩法与架构概念的单一词汇真源, 只写概念定义与边界, 不写代码实现细节. 概念敲定或变更时同步更新本表.

## 1. 战斗核心概念

| 术语 | 英文/标识 | 定义与边界 |
| --- | --- | --- |
| 战斗阵营 | `BattleTeam` (`Myself` / `Enemy`) | 固定两方对抗阵营, 决定站位, 默认朝向, 目标归属与胜负判定 |
| 战斗主角 | `Character` (主角 / 怪物 / Boss) | 阵营内的核心参战实体, 拥有完整战斗属性, 血条, 护盾与能量, 可被选中受击, 其死亡触发整场战斗胜负结算 |
| 伴生灵宠 | `Pet` (灵宠) | 阵营内可选的随行战斗单位 (`0~1` 只), 无血条, 不可被选中攻击或击杀, 不参与胜负判定 (不携带死亡与反击 GA 标签); 基础三维并入主人面板, 技能数值按主人攻击力结算, 其主动 GA 监听回合推进按间隔回合立即插队出手 |
| 速度路程行动队列 | `ActionQueue` (`RoundDistance = 10000`) | 战斗核心调度机制: 参战主角普攻 GA 初始化时按 `10000 / Speed` 排入队列, 出手后按当前速度续排; 累计路程每跨过 `10000` 进入下一回合; 满能量大招, 反击, 死亡与灵宠行动由各自 GA 走立即插队 |
| 实时步进演算 | Live Step Simulation | 本项目唯一战斗执行模式: 每轮到一条行动即刻播放真实 Spine 动画, 在打击事件帧 (`show`) 现场执行 GAS 数值结算与受击特效, 动画结束后推进下一行动, 不维护独立离线回放双轨 |
| 万分比 | Basis Points (`bps`, `10000 = 100%`) | 战斗中所有概率, 抗性, 技能倍率与增减伤修正的统一计量口径 |
| 六维战斗属性与六抗 | Six Combat Stats & Resistances | 暴击/抗暴, 连击/抗连击, 闪避/抗闪避, 反击/抗反击, 击晕/抗击晕, 吸血/抗吸血; 生效概率为攻方属性减守方对应抗性后钳制至 `[0, 10000]` |
| 双属性集分层 | `UnitAttributeSet` / `BattleAttributeSet` | Base 层 `UnitAttributeSet` 由 `Unit` 默认持有, 承载跨玩法通用面板属性 (四维, 六维六抗, 增减伤与治疗修正); Battle 层 `BattleAttributeSet` 仅战中挂载, 承载动态资源与结算入口 (`HP / Shield / Energy / MaxEnergy / IncomingDamage / IncomingHeal / OnUnitDied`) |
| 战斗组件 | `BattleComponent` | Unit 通用 ASC 的战斗扩展与 `BattleFlowComponent` 交互桥: 仅保存本局授予的 GA 标签句柄表, 流程弱引用与单位身份 (`BattleTeam` / `UnitTag`), 负责授技, 按 Tag 激活 GA 与入队/结束桥接, 不承载属性集, Buff 记账或技能查表 |
| 能量与大招 | `Energy` / `ActiveSkill` | 主角战中动态资源, 上限 `10000`; 普攻充能 `2000`, 受击按掉血比例充能 (单次封顶 `5000`), 反击不充能不耗能; 大招 GA 自主监听能量属性变化, 能量满时立即插队消耗能量释放, 不替代普攻队列 |
| 单表双轨技能 | `DT_Skill` + `LuaModulePath` | 全部战斗能力 (普攻, 大招, 反击, 死亡, 灵宠主动, 被动触发) 统一收纳于单一 `DT_Skill` (主键 `SkillTag`); 常规技能走 C++ 通用 GA + 原子效果纯配置执行, 少量特殊技能在同行填 `LuaModulePath`, 经 GA 基类 UnLua 轻桥做全量或局部钩子覆写 |
| 原子效果原语 | `AtomicEffect` | 技能系统的最小正交结算单元, 固定收敛为 8 类: 直伤, 治疗, 护盾, 能量变更, 属性 Buff, 状态控制, 持续效果 (DoT/HoT), 追加行动; 所有技能均由原语数组数据组合而成 |
| 回合制 Buff 与 DoT | Turn-Based GE (`ASC` 内聚) | 战斗内所有增益, 减益, 控制, 持续伤害与回合冷却统一由原生 `Infinite GE` 承载, 由 `UCleanSoftTissueAbilitySystemComponent` 按 `FGameplayTag` 时机 (`Battle.Tick.RoundStart / OwnerAction`) 驱动寿命递减, 周期 Instant GE 与到期移除, 绝不使用真实秒数定时器 |
| 语义动画槽位 | `UnitAnimSlot` | 屏蔽不同 Spine 骨骼命名差异的统一动作抽象 (`Idle / Attack / Skill / Hit / Death / Run`); 导入管线把原始动画名归一化为 `idle / attack / skill / hit / death / run`, 视觉层只做一对一映射 |
| 命中事件帧 | Spine `show` Event | 攻击与技能 Spine 骨骼内嵌的标准事件标记, 指示挥击命中或弹道发出的精确时刻, 用于触发实时 GAS 结算与受击表现 |
| GAS 属性与战斗反馈 | `AttributeChange / TagCount / BattleFeedback` | 战斗表现同步的三条通道: 血量/护盾/能量走 `ASC` 的属性变更委托 `OnAttributeValueChanged`; 眩晕/灼烧等状态由 HUD 每帧直读 `GetGameplayTagCount`; 飘字/暴击/闪避/治疗走 `UCleanSoftTissueBattleComponent::OnBattleFeedback` (`ADR_0006` 修订) |

## 2. 配置表与资产概念

| 术语 | 资产路径 / 标识 | 定义与边界 |
| --- | --- | --- |
| 怪物表 | `DT_Monster` | 怪物与 Boss 唯一战斗配置真源, 含完整战斗属性, 技能 ID, 可选默认伴生灵宠 ID 与骨骼标签 |
| 灵宠表 | `DT_Pet` | 灵宠唯一战斗配置真源, 含主人属性加成, 主动技 ID, 出手间隔回合数, 被动技列表与骨骼标签 |
| 技能表 | `DT_Skill` | 主角, 灵宠, 怪物共用的统一技能配置真源, 以触发时机, 消耗/间隔, 动作特效与原子效果数组表达技能 |
| 战斗特效表 | `DT_BattleEffect` | 战斗 Spine 特效配置真源, 定义挂点方式 (施法者/受击者/弹道/全屏/状态环), 偏移, 缩放与飞行速度 |
| 骨骼总表 | `DA_BattleSpineRegistry` | 全局唯一的 `GameplayTag -> Spine4.3 资产` 映射总表, 支持沿父级 Tag 自动回退查找 |

## 3. 工程治理与多 Agent 协作概念

| 术语 | 标识 | 定义与边界 |
| --- | --- | --- |
| 权限门 | `prototype_permissions.yaml` | 源码文件改动权限的唯一真源 (`YES / ASK / NO`), `NO` 节点未经正式切换绝对只读 |
| 架构看板 | `ArchitectureBoard.html` | 自动扫描 C++ 与 Lua 生成的依赖与权限可视化工具, 每次源码改动收工必刷 |
| 单向派单 | Antigravity -> CodeBuddy | Antigravity 负责调研, 拷问定稿与维护 `Docs/`, CodeBuddy 按定稿方案负责编码, 编译, 灌库与验收 |
