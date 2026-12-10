# 文档索引

> 读者: 人 (项目负责人) 与 AI 助手.
> 规则: 新增或移动任何 `Docs/` 下的文档, 同一次提交内更新本表. 未登记的文件视为待归档.
> 路径相对仓库根; 目录扁平化迁移完成前, 等同路径位于 `Game/CleanSoftTissue/` 下.

## 1. 规则, 技能与总索引

| 文档 | 读者 | 状态 | 用途 |
| --- | --- | --- | --- |
| `AGENTS.md` | AI | 生效 | 全库共享底层 AI 规则: 技术栈, 硬规则, 权限门, 书写规范, 多机同步 |
| `.agents/skills/grill-with-docs/SKILL.md` | Antigravity | 生效 | 定制版拷问与文档沉淀技能 |
| `Docs/README.md` | 人 + AI | 生效 | 本索引 |
| `Docs/GLOSSARY.md` | 人 + AI | 生效 | 全局领域术语表: 玩法与架构单一词汇真源, 不写实现 |
| `Docs/Repo/RepoGovernance.md` | 人 + AI | 生效 | 文件治理总纲: 四分类, 白名单规则, 跨机规则, 执行顺序, 验收标准 |

## 2. 仓库治理

| 文档 | 读者 | 状态 | 用途 |
| --- | --- | --- | --- |
| `Docs/Repo/FlattenRunbook.md` | 人 | 待执行 | 目录扁平化的前置条件, 分步命令, 逐步校验与回滚点 |
| `Docs/Repo/EngineAssociationDiff.md` | 人 | 待批准 | `.uproject` 与 UnLua UBT props 的精确 diff; 插件目录改动需单独批准 |
| `Docs/Repo/ArchiveList.md` | 人 | 待执行 | 移出版本控制的文档清单与本机归档去向 |

## 3. 换机与构建

| 文档 | 读者 | 状态 | 用途 |
| --- | --- | --- | --- |
| `Docs/Setup/NewMachineChecklist.md` | 人 | 生效 | 新机器三步开工与失败排查表 |

## 4. 决策记录 (ADR)

> 全项目唯一 ADR 目录. 后续通过 `grill-with-docs` 敲定的硬架构决策顺编 `ADR_0004+` 并同步登记本表.

| 文档 | 读者 | 状态 | 结论 |
| --- | --- | --- | --- |
| `Docs/Decisions/ADR_0001_单层Game包裹UE工程.md` | 人 + AI | 已定 | 消除重复子层, 仓库根放 `Docs/` 与 `Tools/`, UE 工程本体统一收拢到单层 `Game/` |
| `Docs/Decisions/ADR_0002_引擎固定别名.md` | 人 + AI | 已定 | `EngineAssociation` 固定为别名 `CSTEngine58`, 每机注册 |
| `Docs/Decisions/ADR_0003_AI过程产物不入库.md` | 人 + AI | 已定 | 过程产物移出版本控制, 仅白名单放行三处声明式配置与 `Docs/` 定稿文档 |
| `Docs/Decisions/ADR_0004_战斗实时演算与原子效果降熵架构.md` | 人 + AI | 已演进（`ADR_0008`） | 保留速度队列、伴生灵宠、原子原语与平滑防御公式；单机实时演算已被`ADR_0008`服务端战报演出管线取代 |
| `Docs/Decisions/ADR_0005_战斗组件瘦身与全GA数据Lua混合架构.md` | 人 + AI | 已演进（`ADR_0008`） | 双属性集分层概念留作参考；客户端战斗GA与UnLua技能钩子将在`ADR_0008` M1收口退役 |
| `Docs/Decisions/ADR_0006_战斗UI三轨GAS解耦与表现回传.md` | 人 + AI | 已演进（`ADR_0008`） | 战斗HUD由直绑GAS演进为订阅战报播放器状态与反馈事件 |
| `Docs/Decisions/ADR_0007_ASC内聚回合制GE并退役Buff组件.md` | 人 + AI | 已演进（`ADR_0008`） | 回合制Buff/DoT离散时机语义迁移至Go服务端战斗核，客户端不再承载战斗GE |
| `Docs/Decisions/ADR_0008_轻联网三玩法与服务端战报演出架构.md` | 人 + AI | 已定（战斗局形态由`ADR_0009`扩展） | 同仓库`Server/`（Go + SQLite）轻服务端、全程轻联网三玩法（单机AI/异步真人幽灵随机匹配/房间码双人1v1）+演武测试、唯一战报演出管线并退役客户端实时GAS、统一`ShopTier`商店与预留Steam登录 |
| `Docs/Decisions/ADR_0009_方案D单主角斩首与动态堆栈五单位架构.md` | 人+AI | 已定 | 正式立项方案D：唯一主角死即终局、动态堆栈至多5单位（默认只打最前+极少数技能破例）、场外限1独立可战死灵宠+场内召唤与满员溢出、Brotato属性派生、ISMC三层视觉分级、9接缝分两期与特批Go战斗核单测 |

## 5. 架构看板与规则工作台

> `Docs/Architecture/` 只放架构看板工具与权限数据; `Docs/Rules/` 只放 `AGENTS.md` 可视化规则工作台工具.

| 文档 | 读者 | 状态 | 用途 |
| --- | --- | --- | --- |
| `Docs/Architecture/prototype_permissions.yaml` | AI + 工具 | 生效 | 源码文件改动权限唯一真源 (YES / ASK / NO) |
| `Docs/Architecture/ArchitectureBoard.html` | 人 | 自动生成 | 架构看板; 由 `architecture_board.py` 刷新, 不手改 |
| `Docs/Architecture/architecture_board.py` | 人 | 生效 | 看板生成与实时服务 (`--serve`, 默认端口 8765) |
| `Docs/Architecture/prototype_layout.json` | 工具 | 自动生成 | 看板布局真源 |
| `Docs/Architecture/prototype_notes.json` | 工具 | 自动生成 | 类架构备注与设计约束 |
| `Docs/Architecture/prototype_edges.json` | 工具 | 自动生成 | 用户手动连线关系 |
| `Docs/Architecture/prototype_visibility.json` | 工具 | 自动生成 | 节点显隐 |
| `Docs/Rules/OpenRulesBoard.bat` | 人 | 生效 | 一键启动 `AGENTS.md` 本地可视化规则工作台 |
| `Docs/Rules/rules_board.py` | 人 | 生效 | 规则工作台生成与实时服务 (`--serve`, 默认端口 8766) |
| `Docs/Rules/RulesBoard.html` | 人 | 自动生成 | `AGENTS.md` 离线浏览页; 由 `rules_board.py` 刷新, 不手改 |

## 6. 方案与拷问定稿 (`Docs/grill-me/`)

> 存放 `grill-with-docs` 产出的定稿设计方案（只放定稿结论，不放聊天过程）。

| 文档 | 读者 | 状态 | 用途 |
| --- | --- | --- | --- |
| `Docs/grill-me/Plan_AntigravityToCodeBuddyDelegation.md` | 人 + AI | 已废弃 | 早期 Antigravity 单向派单 CodeBuddy 协同方案（已取消派单机制，规则与脚本已移除） |
| `Docs/grill-me/Plan_M2_XunDaoBattle.md` | 人 + AI | 待批准 | 《寻道挂机》M2 战斗里程碑执行规格：实测已实现项清单、5 个战斗核真缺陷、3 张缺资产表补齐、战报口径补齐、权限门清单与 8 条验收标准 |
| `Docs/grill-me/Plan_M3M4M5_XunDaoDelivery.md` | 人 + AI | 待批准 | 《寻道挂机》M3~M5 执行规格：M3 经济／抽卡／配装的已实现清单与 2 处接缝、M4 六面板无头烤制与 Lua 绑定、M5 12 项实机验收与打包收口 |
| `Docs/grill-me/Plan_M6_SkillPresentation.md` | 人 + AI | 待批准 | 《寻道挂机》M6 技能表现规格：顿帧／震屏／闪白／击退／粒子／伤害数字／分层音效七项的表现术语对照、T0~T3 分层策略、性能预算与五步施工顺序 |
| `Docs/grill-me/Plan_SchemeD_CombatOverhaul.md` | 人+AI | 生效 | 方案D战斗与构筑重构总蓝图：单主角斩首制、动态堆栈5单位（`SpawnPlacement`/`TargetPolicy`/`OverflowPolicy`）、Brotato属性派生与4大流派、ISMC三层渲染规格、9接缝与Phase 1（含20局标定）/Phase 2分期施工清单 |
| `Docs/grill-me/Plan_SchemeD_Phase2_ConfigSpec.md` | 人+AI | 生效 | 方案D Phase 2完整内容与CSV配表规格书：8召唤物（对齐`T_SummonAtlas_2048` 0~7）、12宠独立可战死属性、招式与灵宠技极少数破例`TargetPolicy`标定、10门召唤/亡语/溢灵秘术与4道体Phase 2平衡校准 |
| `Docs/grill-me/Plan_OnlineSAPArchitecture.md` | 人 + AI | 生效 | 轻联网三玩法与服务端战报演出架构总蓝图：Go + SQLite服务端、HTTP/WS协议、战报剧本结构、统一`ShopTier`商店、客户端减法清单与M0~M5分期施工路线 |
| `Docs/grill-me/Plan_M0M1_ServerAndReplayExecution.md` | 人 + AI | 已完成 | M0 + M1 直接执行施工清单：共享CSV配置源、Go权威战斗服务端、UE纯战报演出管线、演武测试切换与客户端旧GAS退役 |
| `Docs/grill-me/Plan_BattleFinalArchitecture.md` | 人 + AI | 历史方案 | 早期单机实时GAS战斗定稿架构（已由`Plan_OnlineSAPArchitecture.md`与`ADR_0008`取代） |
| `Docs/grill-me/Plan_M1M2_BattlePlayableClosure.md` | 人 + AI | 历史方案 | M1~M2 早期闭环方案 (已并入并由 `Plan_BattleFinalArchitecture.md` 取代) |
| `Docs/grill-me/Plan_BattleComponentAndGASRefactor.md` | 人 + AI | 生效 | BattleComponent 瘦身, 双属性集分层, 全 GA 自主入队与单表 DT_Skill + UnLua 轻桥混合重构方案 |
| `Docs/grill-me/Plan_BattleSystemArchitectureRefactor.md` | 人 + AI | 进行中 | 战斗系统架构降熵, 单机实时演算, 2v1/2v2 伴生灵宠, 四表归一与分期实施蓝图 |
| `Docs/grill-me/Plan_UnitAbilityAndPetBattleDecoupling.md` | 人 | 历史方案 | Unit 技能容器与灵宠战斗解耦方案 |
| `Docs/grill-me/UnitAbilityAndPetBattleLayeringReview.md` | 人 | 历史结论 | 上述方案的分层取舍复盘 |

## 7. 设计与参考

| 文档 | 读者 | 状态 | 用途 |
| --- | --- | --- | --- |
| `Docs/UI_Design_V3_SAP/` | 人 | 现行 | UI 视觉第三版四方向（宋卷、敦煌、圆相、Bento），其中 Bento 方向已落地为现行 UI |
| `Docs/UI_Wireframe_XunDao/` | 人 | 现行 | 《寻道挂机》MVP 的 32 套 UI 白模（12 套整体框架 + S04 的 10 套风格变体 + 左侧六页导航的 10 套）+ 控件库 + 生成器脚本 |
| `Docs/UI_Design_V4_Wenren/` | 人 | 现行 | 文人水墨·高明调风格对照台：大厅与战斗 HUD 静态稿、墨阶表、现有 Token 对比度审计；纯 CSS 与内联 SVG 生成，双击直开 |
| `Docs/Reference/BattleDeferredFeatures.md` | 人 + AI | 参考 | 战斗能力延后实现清单 (原在源码树 `Private/Gameplay/Battle/Abilities/`) |
| `Docs/SuperPetsAuto/` | 人 + AI | 参考 | 《Super Auto Pets》逆向资料与四份架构/对局/玩法/回放技能分析报告 |

## 8. 已移出版本控制的文档

按 `ADR_0003`, 下列文档不入库, 迁移时移动到仓库根同级的 `CleanSoftTissue_ai_archive\` 后从索引移除. 明细见 `Docs/Repo/ArchiveList.md`.

| 原位置 | 数量 | 性质 |
| --- | --- | --- |
| `.codebuddy/plans/` | 1 | CodeBuddy 计划 |
| `Game/CleanSoftTissue/.codebuddy/plans/` | 7 | CodeBuddy 计划 |
| `Game/CleanSoftTissue/Source/CleanSoftTissue/.codebuddy/` | 20 md 加 1 mdc | CodeBuddy 计划与"向上找 AGENTS.md"规则 |
| `.workbuddy/memory/` | 11 | 旧工具会话记忆 |
| `.workbuddy/audit/` | 3 md 加 1 txt | 旧工具审计报告 |
| `.workbuddy/recompile_gamemode_bp.py` | 1 | 旧工具一次性调试脚本 |

## 9. 维护约定

- 文档标题下三行固定写: 记录时间, 读者, 状态. 状态取值: 生效 / 待执行 / 待批准 / 历史方案 / 历史结论 / 已废弃.
- 标点只用 ASCII, 与 `AGENTS.md` 书写规范一致.
- 结论类文档只写最终结论与依据, 不贴会话过程; 过程记录属 AI 产物, 不入库.
- 同一主题只保留一份现行文档, 被取代的旧文档状态改为 `已废弃` 并在索引里注明取代者.
- `Docs/Architecture/` 只放看板工具与权限数据; 新增设计方案统一入 `Docs/grill-me/`, 新增硬架构决策入 `Docs/Decisions/ADR_NNNN_*.md`, 术语定义入 `Docs/GLOSSARY.md`.
