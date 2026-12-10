# 《寻道挂机》M6 技能表现执行规格

> 记录时间：2026-12-11。
> 读者：人（项目负责人）与 AI。
> 状态：待批准。
> 前置：M3 数据与环境已就绪，M4 十个白模界面已烤制，M5 除打包外已收口。

## 1. 目标

不追求「更炫」，追求三件可验收的事：**打得实**（有重量）、**看得清**（不丢信息）、**耐看**（重复一百次不烦）。

在 1× 全自动、玩家可能长时间离屏挂机的前提下，为技能建立可辨识的打击弧与阵营可读性。特效强度按档位分层：**小技能克制，大招放开**。

## 2. 七个表现要素与术语对照

| 要素 | 专家术语 | 来自哪门学科 | 落点 |
| --- | --- | --- | --- |
| 命中时停一下 | `Hit Stop`（顿帧） | 格斗游戏 / 动画原理 | `UCleanSoftTissueBattleFlowComponent` 压参战单位 `CustomTimeDilation`，40~70ms 后恢复 |
| 镜头震一下 | `Camera Trauma`（创伤值震屏） | 人因工程 | 开启组件 tick，创伤值按平方衰减，偏移只加在相机 X/Z |
| 怪物闪白 | `Hit Flash`（受击顶点色脉冲） | 实时渲染 | `USpineSkeletonRendererComponent::Color` 顶点 tint，连续 1~2 帧拉到近白再回落 |
| 被击退 | `Knockback`（加性位移） | 动画十二法则 | 记录 `SlotBaseLocation`，位移作为**加性偏移**叠加，不覆盖权威站位 |
| 粒子 | `VFX Cue`（特效挂接） | 合成与摄影 | 复用 `DT_BattleEffect` 的 `Caster/Target/Projectile/FullScreen` 五种挂接 |
| 伤害数字 | `Floating Combat Text`（飘字） | 信息设计 | 世界空间投影到屏幕，按暴击/治疗/护盾分色与字号 |
| 分层音效 | `Layered SFX`（三明治音效） | 电影声音设计 | 起手音 / 命中体音 / 尾音三段，命中体音提前 2 帧 |

## 3. 分层策略（已拍板）

| 档 | 对象 | 表现组合 | 遮挡策略 |
| --- | --- | --- | --- |
| **T0** | 普攻 | 闪白 + 微震屏 + 伤害数字 | 零遮挡 |
| **T1** | 普通招式 | T0 + 单帧 Spine 特效 + 击退 | 不遮血条与能量 |
| **T2** | 满能大招 | T1 + 全屏压暗 + 专属 Spine + 速度斜坡 + 强震屏 | 遮战场，但留顶部数据带与主角条 |
| **T3** | Boss 机制 | T2 + 全屏边框警示 + 短时调色 | 同 T2，另加提前 0.3 秒 Telegraph |

档位不新增配置列，由 `DT_Trick` 已有的 `Category` 与 `XunDaoCategory` 推导。

## 4. 性能预算

| 约束 | 上限 | 依据 |
| --- | --- | --- |
| 同屏 Spine 骨骼 | 10 套 | ADR_0009 已定 |
| 单帧特效覆盖面积 | T0/T1 ≤ 0.5 倍屏幕，T2 ≤ 2 倍，T3 ≤ 2.5 倍 | `Overdraw Budget` |
| 同时播放特效数 | ≤ 6 | 超出按 `Salience` 降级而非丢弃 |
| 震屏 | 单次 trauma ≤ 0.35，1 秒累计 ≤ 0.6 | `Vestibular Safety` |
| 帧率 | 60 帧稳定 | 实机实测 |

## 5. 施工顺序

| 步 | 内容 | 依赖 |
| --- | --- | --- |
| **M6-1** | 顿帧 + 震屏 + 闪白 + 击退（四项纯代码，不需要任何新资产） | 无 |
| **M6-2** | 伤害数字：新增世界空间飘字承载与暴击/治疗/护盾分色 | M6-1 的反馈通道 |
| **M6-3** | 粒子：把 `DT_BattleEffect` 的十行扩到覆盖五类招式，接 `FullScreen` 与 `Projectile` | 现有 20 套 Spine 特效素材 |
| **M6-4** | 分层音效：起手 / 命中体 / 尾音三段，命中体音提前 2 帧 | 需新增音频资产 |
| **M6-5** | 变体池对抗习惯化：同类技能备 2~3 套表现，按触发计数轮换 | M6-1~M6-4 全就绪 |

## 6. 实现约束

- **闪白只能经 `UCleanSoftTissueUnitVisualComponent` 暴露**：`Public` 头文件不得出现 SpinePlugin 类型，这是 `prototype_notes.json` 里该类的既有约束。
- **击退不得改写权威站位**：`RefreshSlotLocations` 是唯一站位真源，击退以加性偏移叠加并在计时结束后归零。
- **顿帧不得冻结 UI**：只压参战单位的 `CustomTimeDilation`，不动全局 time dilation，否则界面与倒计时会一起卡住。
- **震屏必须有开关**：沿用 `Vestibular Safety` 上限，并提供一键关闭。

## 7. 权限门清单

`prototype_permissions.yaml` 当前 96 个节点无 `NO` 条目，本次触达均为 `YES` 或未收录（默认 `YES`）。

| 文件 | 节点 | 权限 |
| --- | --- | --- |
| `Public/Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.h` | `cls_UCleanSoftTissueUnitVisualComponent` | YES |
| `Private/Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.cpp` | 同上 | YES |
| `Public/Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h` | `cls_UCleanSoftTissueBattleFlowComponent` | YES |
| `Private/Gameplay/Battle/CleanSoftTissueBattleFlowComponent.cpp` | 同上 | YES |
| `Private/Gameplay/Battle/Framework/Common/CleanSoftTissueBattleHelper.cpp` | `cls_FBattleAtomicEffectSpec` 所属模块 | YES |
| `Config/Csv/DT_BattleEffect_Import.csv` | 未收录 | YES（默认） |

## 8. 验收标准

1. 每次普攻命中，单位有可见闪白，画面有一次轻微震动，伤害数字弹出。
2. 满能大招释放时，有顿帧、有明显震屏、有全屏压暗，但顶部数据带与主角条始终可读。
3. 被击退的单位会在前补刷新后仍站在正确槽位，不发生瞬移。
4. 同屏 10 套 Spine + 特效稳定 60 帧。
5. 连续观看同一技能 50 次，表现有变体轮换，不产生明显疲劳。
6. 震屏可一键关闭，关闭后其余表现不受影响。

## 9. 明确不做

- 不引入 Niagara 或新的粒子管线，全部走 Spine 特效与 UMG。
- 不做屏幕空间扭曲、色差、径向模糊等后处理特效（超出 MVP 表现预算）。
- 不为单个技能写特例代码，全部由 `DT_BattleEffect` 与档位推导驱动。
