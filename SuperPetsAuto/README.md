# Super Auto Pets 逆向资料库

> 来源：Steam 版《Super Auto Pets》（Unity 6 IL2CPP），本机逆向。
> 产物路径：`H:\CleanSoftTissue\CST\SuperPetsAuto`（从 H:\sap-reversing 与 Steam 目录归档而来）。

## 目录结构

```
SuperPetsAuto/
├── README.md                        ← 本文件（先看这个）
├── Game/                            ← Steam 游戏本体完整副本（472.6 MB，含 GameAssembly.dll 等）
└── Reversing/
    ├── reports/                     ← 4 份逆向报告（结论在这里）
    │   ├── SAP架构分析报告.md              （整体架构：无头核心+Unity壳+种子驱动）
    │   ├── SAP对局全流程架构报告.md         （进局→回合→战斗→结算全生命周期）
    │   ├── SAP三玩法战斗流程解包报告.md      （Versus / Arena / BullyRush 三模式）
    │   └── SAP战斗回放与技能系统设计报告.md  （两层回放架构 + 技能四元组设计）
    ├── dump/                        ← Il2CppDumper 完整产物（~253 MB）
    │   ├── dump.cs                  （36.6MB：全量类定义+方法签名+字段偏移）
    │   ├── il2cpp.h                 （64.3MB：C头文件，供 Ghidra/IDA）
    │   ├── script.json              （120.6MB：函数地址映射，可导入 Ghidra/IDA）
    │   ├── stringliteral.json       （字符串常量，含服务端端点/源码路径泄露）
    │   ├── strings.txt / types.txt / enums.txt / namespaces.txt
    │   └── DummyDll/                （117 个还原 DLL，SpacewoodCore2.dll=游戏逻辑核心，
    │                                  可用 ILSpy/dnSpy 浏览完整类型树）
    └── tools/                       （Il2CppDumper 二进制 + 支持 metadata v39 的自编译源码）
```

## 核心结论速览（详细看 reports/）

**架构总纲**：逻辑与表现彻底分离。规则全在 `Spacewood.Core`（纯 C#，零 Unity 依赖，
服务器可直接引用同一份代码）；`Spacewood.Unity` 只是渲染壳。

**对战同步**：服务端预解析整场战斗，只下发 `BattleModel{双方阵容快照 + masterSeed +
已算好的 Outcome}`（<2KB）。客户端用同一套 `BoardResolver` 确定性重演并做哈希对账。
无帧同步、无命令流；回放/观战/断线重连是免费副产品。

**回合内协议**：11 个 REST 动作端点（roll/play/sell/stack/choose/commit/end…），
每个请求带 `BuildId + BoardHash + 冻结列表`，服务器跑 Mutator 管道返回全新 BoardModel。

**技能系统**：四元组声明 `Trigger(234种) × Condition(37种) × Targets(21种) × Effect(60+种)`，
覆盖 976 个技能 ID。Effect 只产事件不摸状态，98 个 BoardMutator 消费事件改棋盘——
确定性来自"状态变更收口到管道"。

**三玩法**：共用同一战斗引擎，差异仅"对手来源"——Versus（真人匹配，600秒后转异步）、
Arena（打其他玩家历史阵容快照"幽灵"）、BullyRush（打官方 Boss，固定 ShopSeed 纯拼运营）。

## 对 CST 的参考价值

与 ADR_0004~0007 的战斗架构决策高度共振：
- Effect 产事件 → Mutator 管道消费 ≈ CST 的 ASC 内聚回合制 GE 退役 Buff 组件方向
- 种子驱动确定性战斗 ≈ CST 战斗实时演算中的确定性诉求
- 逻辑/表现分离（Spacewood.Core 可服务端复用）≈ CST 单层 Game 包裹 UE 工程的解耦目标

## 逆向入口（继续挖的时候用）

1. 浏览类型树：ILSpy 打开 `Reversing/dump/DummyDll/SpacewoodCore2.dll`
2. 查类/字段：grep `Reversing/dump/dump.cs`（四份报告尾部都有行号索引）
3. 反汇编（看数值表/算法）：把 `Game/GameAssembly.dll` + `Reversing/dump/script.json`
   导入 Ghidra/IDA
4. 查端点/文案：grep `Reversing/dump/strings.txt` 与 `stringliteral.json`

## 已知局限

- Arena 积分表数值嵌在机器码里，静态 dump 看不到，需 Ghidra 反汇编 `GetVictoryPointsList`
- `third_party` 无涉及；本库不含反编译的具体宠物技能数值工厂（`AbilityConstants.cctor`
  在 IL 层，需动态调试或反汇编获取）
