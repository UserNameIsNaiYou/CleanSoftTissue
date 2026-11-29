# ADR 0005: 战斗组件极简瘦身, 双属性集分层与全 GA 单表 Lua 混合架构

> 记录时间: 2026-11-29. 读者: 人 + AI. 状态: 已定.

## 背景

在完成 `UCleanSoftTissueBattleFlowComponent` 以 `Battle.Unit.*` 标签统一管理全场单位与严格 `CurrentActiveActionTag == ActionTag` 结束校验后, 既有 `UCleanSoftTissueBattleComponent` 暴露出四类结构性债务:

1. **职责过重与字段膨胀**: 单类膨胀至 1096 行与 22 个成员变量, 混杂了 4 个已失效的对等单位弱引用 (`OwnerCharacter/EnemyCharacter/AllyPet/EnemyPet`, 新版 Flow 已停止注入), 11 个硬编码角色/灵宠技能槽位与旧数字 ID 字段, 动态属性集, 每单位各持一份的 `SkillExecutor` 查表缓存以及 350 行回合 Buff 记账.
2. **满能量静默路由与新 Flow 校验冲突**: 旧 `TryActivateBattleAbilityByTag` 在弹出普攻标签时静默改激活大招标签, 导致大招结束回传大招标签与 `CurrentActiveActionTag` 不一致而触发 `BattleActionFinished Error` 卡死流程.
3. **普通玩法与战斗属性归属错位**: `ACleanSoftTissueUnit` 在非战斗玩法需要承载面板属性, 但现状只有空 `ASC`, 面板属性被错放进战斗侧 `BattleAttributeSet` 并由 `BattleComponent` 动态创建.
4. **特殊技能 Lua 定制路径缺失**: `DT_Skill` 已统一承载常规原子效果技能, 但少量机制特殊的技能需要用 Lua 重写逻辑, 同时要求全技能仍归于同一张 `DT_Skill` (以 `GameplayTag` 为主键), 遵守蓝图不写逻辑, 且规避 UnLua 按 `UClass` 1:1 绑定模块的限制.

## 决策

1. **双属性集分层 (`Base` 面板 + `Battle` 动态资源)**:
   - 在 `Base/Core/Unit/Component/` 新增 `UCleanSoftTissueUnitAttributeSet`, 由 `ACleanSoftTissueUnit` 默认创建并挂载到通用 `ASC`, 承载跨玩法面板属性 (基础四维, 六维六抗, 暴伤/最终/灵宠增减伤, 治疗加成), 供洞府, 装备, 养成与战斗共同读写.
   - `Gameplay/Battle` 保留 `UCleanSoftTissueBattleAttributeSet`, 仅保留战中动态资源与结算入口 (`HP`, `Shield`, `Energy`, `MaxEnergy`, `IncomingDamage`, `IncomingHeal`, `OnUnitDied`, `OnDamageResolved`, `OnHealResolved`), 仅在战中挂载到宿主 `ASC` 并在战斗组件销毁时卸载; 其血量上限钳制通过宿主 `ASC` 读取 `UCleanSoftTissueUnitAttributeSet::MaxHP` (`Gameplay -> Base` 单向依赖).
2. **`UCleanSoftTissueBattleComponent` 极简瘦身 + 正交拆出 Buff 组件与全局技能子系统**:
   - `BattleComponent` 回归纯粹定位: Unit 通用 ASC 的战斗 GA 扩展 + 与 `BattleFlowComponent` 交互的队列桥. 成员变量收敛为 4 项: `BattleAbilityHandlesByTag` (`TMap<FGameplayTag, FGameplayAbilitySpecHandle>`), `BattleFlowComponent`, `BattleTeam`, `UnitTag`.
   - 彻底删除 4 个失效对等引用与 11 个硬编码技能槽位/旧 ID/灵宠布尔字段; 目标单位一律由 GA 按需通过 `BattleFlowComponent->FindBattleUnit / FindBattleUnitsByTag` 查询.
   - 技能表索引与无状态规则执行从每单位各持一份的 `SkillExecutor` 收归全局单份 `UCleanSoftTissueBattleSkillSubsystem` (`UWorldSubsystem`, 同时兼容真实对局与无 `GameInstance` 的无头自动化测试).
   - 回合制 `ActiveBuffs` 记账与 `RoundStart` DoT 推进抽离到独立轻量组件 `UCleanSoftTissueBattleBuffComponent`, 与 `BattleComponent` 同级挂在参战单位上.
3. **全能力统一入池 + GA 自主入队与事件触发 (含大招语义演进)**:
   - `FBattleUnitData` 新增 `TArray<FGameplayTag> BattleSkillTags`; 普攻, 满能大招, 反击, 死亡, 灵宠主动, 被动触发这 6 类能力全部收录进同一张 `DT_Skill` (RowName = `SkillTag`), `BattleComponent` 只做统一循环授技, 不含任何主角/灵宠分支.
   - GA 授予后在 `OnBattleAbilityGranted` 自主决定入队或订阅时机:
     - 普攻 GA: 初始化按 `Speed` 入队, 动作完结后按需连击, 触发目标反击并按当前 `Speed` 续排.
     - 满能大招 GA: 初始化监听宿主 `ASC` 的 `Energy` 属性变化, 满能即自主调用立即插队 (`bImmediately = true`), 不替代普攻队列, 与普攻完全正交解耦 (演进更新 `ADR_0004` 中"满能替代当次普攻"的旧约定).
     - 灵宠主动 GA: 初始化订阅 `Flow->OnBattleRoundChanged`, 满足 `CooldownRounds` 即自主立即插队.
     - 死亡 GA: 初始化订阅 `BattleAttributeSet->OnUnitDied`, 血量归零立即插队, 激活后播死亡动画并调用 `TryStopBattle` 结算胜负; 未授予死亡/反击 Tag 的灵宠天然不死不反击.
     - 反击 GA: 初始化不入队, 受击触发反击且目标持有该能力时立即插队.
     - 被动触发 GA (`UCleanSoftTissueBattlePassiveGA`): 初始化按 `DT_Skill.TriggerTiming` 自主订阅 Flow 回合委托, GAS 原生 `ASC->HandleGameplayEvent` 或 `HP` 属性变化委托, 不进入速度行动队列.
4. **单表 `DT_Skill` + `BattleGA` 基类 UnLua 轻桥 (方案 3)**:
   - `FSkillConfigRow` 新增可选字段 `FString LuaModulePath`; 留空走纯 C++ 配置执行, 非空则在 `UCleanSoftTissueBattleGA` 基类 `.cpp` 的关键生命周期钩子 (`OnBattleAbilityGranted`, `ActivateAbility`, `OnHitFrameReached`, `OnActionAnimationComplete`, `EndAbility`) 经 `UnLua::FLuaEnv` + `UnLua::CallTableFunc` 转发至 `Lua/gameplay/battle/skills/dispatcher.lua`, 由分发器按模块路径加载并为每个 GA 实例维护独立 Lua 状态表.
   - 任意 GA 子类 (普攻/大招/灵宠/被动等) 均可只覆写个别钩子 (如仅覆写 `OnHitFrameReached`), 未覆写的钩子自动回退至 C++ 默认配置逻辑; `Public/` 头文件保持零 UnLua 依赖, 零蓝图资产膨胀, 无头 C++ 测试在 LuaEnv 未启动时安全回退 C++.

## 理由

- 双属性集分离了"养成通用面板"与"单局战斗临时资源", 既对齐 Unit 在非战斗玩法的属性职责, 又避免非战斗实体暴露 `IncomingDamage` 等战中瞬态概念.
- 4 成员的 `BattleComponent` 与全能力统一入池彻底消除了"每新增一种单位角色就要加布尔和技能槽位"的腐化路径, 同时自然修复 `BattleActionFinished` 标签不匹配死锁.
- `UWorldSubsystem` 让全局 `DT_Skill` 索引只建一次, 并在测试 World 销毁时自动释放, 避免静态状态跨测试污染.
- C++ 基类 `.cpp` 轻桥调 Lua 既避开了 UnLua 按 `UClass` 1:1 绑定的静态限制, 又免去为每个特殊技能新建 `.uasset` 蓝图资产的维护成本, 同时保持 `UnLua` 留在 `PrivateDependencyModuleNames`.

## 后果

- 需按权限门流程临时解锁 2 个 `NO` 节点 (`cls_FBattleUnitData`, `cls_UCleanSoftTissueBattleFlowComponent`) 并新登记 4 个 C++ 节点与 1 个 Lua 分发脚本 (详列于 `Docs/grill-me/Plan_BattleComponentAndGASRefactor.md`).
- 需同步更新 `Docs/GLOSSARY.md` 中大招触发时机, 战斗组件与双属性集定义.
- 既有单元测试 (`CleanSoftTissueBattleFlowTests.cpp`, `CleanSoftTissueBattleSkillExecutorTests.cpp`) 需适配新版 `FBattleUnitData` 与 `BattleSkillTags` 后重新启用并全量通过.

## 被否方案

- **单一属性集整体上移**: 会把 `IncomingDamage`, `Energy`, `OnUnitDied` 等纯战斗运行时状态混入非战斗 Unit, 概念边界不如双属性集清晰.
- **单 C++ `UCleanSoftTissueBattleLuaGA` 实现 `IUnLuaInterface` (方案 1)**: 会迫使 `UnLua` 从 `PrivateDependencyModuleNames` 上升至 `PublicDependencyModuleNames`, 桥接脚本受 `ByPackage` 规则制约只能放在 `Lua/` 根目录, 且特殊普攻/灵宠无法直接继承原有 C++ 模板骨架做局部钩子覆写.
- **一特殊技能一空壳蓝图 `BP_GA_xxx` (方案 2)**: 每新增一个特殊技能多一个 `.uasset` 资产, 无法仅靠 Lua 热更扩展全新特殊技能.
- **满能量由普攻让位插队 (方案 B) 或改 Flow 就地替换队列标签 (方案 C)**: 方案 B 仍让普攻与大招存在耦合认知; 方案 C 需修改锁 `NO` 的 `BattleFlowComponent` 核心队列结构, 侵入面更大.
