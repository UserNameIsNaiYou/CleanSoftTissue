# 仓库文件治理总纲

> 记录时间: 2026-11-27. 读者: 人 (项目负责人) 与 AI 助手.
> 路径约定: 本文所有路径相对仓库根. 目录扁平化迁移完成前, 等同路径位于 `Game/CleanSoftTissue/` 下.
> 状态: 待执行. 本文只定义规则与步骤, 迁移动作由 `Tools/migrate_flatten.ps1` 在人工确认后执行.

## 1. 这份文档解决什么

四个长期痛点, 与本文的对应关系:

| 痛点 | 根因 | 治理载体 |
| --- | --- | --- |
| 换电脑后打不开工程, 或提交里出现别的机器的路径 | 引擎标识写在 `.uproject` 里且每机不同, 插件 props 写死本机引擎绝对路径 | 第 4 节, `Tools/setup_machine.bat`, `ADR_0002` |
| 换电脑后编不过 | 构建命令靠人记, 环境变量没落地, 行尾/编码随机器漂移 | 第 4 节, `Tools/build.bat`, `.editorconfig`, `.gitattributes` |
| 文件夹分工不清, 文档不知道给谁看 | AI 规则, 人读文档, AI 过程产物混在同一棵树里 | 第 3 节, `Docs/README.md` |
| 同名嵌套三层 | 仓库根 / `Game` / 工程名重复嵌套 | 第 5 节, `ADR_0001` |

## 2. 现状证据 (2026-11-27 实测)

仓库与工程:

- 仓库根 (含 `.git`): `H:\CleanSoftTissue\CleanSoftTissue`.
- UE 工程: `H:\CleanSoftTissue\CleanSoftTissue\Game\CleanSoftTissue`, 即仓库根 / `Game` / 工程名, 三层同名.
- 外层父目录另有 `H:\CleanSoftTissue\CST-backup2.bundle.lock`, 属历史备份残留, 与仓库无关.

规模:

- `git ls-files` 7484 个文件, 其中 `Game/CleanSoftTissue` 下 7444 个.
- `.git` 目录约 740MB; 工作区总大小 18.2GB (含 Intermediate, DDC, Saved, Binaries).
- LFS 只覆盖两条路径规则 (`Content/Art/frames`, `Content/Art/icons`), 共 6542 个对象.
- 最大单文件 `Content/Sound/BGM_Battle.uasset` 11.2MB, 未触及 GitHub 100MB 单文件上限.

引擎:

- 编译只用源码版 `H:\UnrealEngine-dev-5.8\UnrealEngine-dev-5.8` (`Engine/Build/Build.version` = 5.8.4).
- 该引擎只构建了 DebugGame 编辑器, 目录里只有 `UnrealEditor-Win64-DebugGame.exe` 与 `UnrealEditor-Win64-DebugGame-Cmd.exe`, 没有 `UnrealEditor.exe`.
- Launcher 安装版 `H:\UE_5.8` (5.8.3) 存在但不用; 两版 CompatibleChangelist 不同, 混用会导致 uasset 版本不兼容.
- `UE_ENGINE_DIR` 在本机 User 与 Machine 级别均为空, AGENTS.md 里"引擎根统一走 UE_ENGINE_DIR"尚未落地.

已确认的跨机故障点:

1. `CleanSoftTissue.uproject` 的 `EngineAssociation` 在 HEAD 里是 `{7D988B41-...}` (另一台机器的引擎标识), 本机注册表只有 `{660A8A15-...}` 与旧的 `{21713DB9-...}`. 结果: pull 后双击工程找不到引擎; 打开后本机又把它改写成自己的 GUID, 形成永久脏 diff.
2. `Plugins/UnLua/Source/UnLuaDefaultParamCollectorUbtPlugin/UnLuaDefaultParamCollectorUbtPlugin.ubtplugin.csproj.props` 已入库, 内容写死 `H:\UnrealEngine-dev-5.8\UnrealEngine-dev-5.8\Engine`.
3. `.gitattributes` 只有 LFS 两条规则, 没有任何换行策略; `core.autocrlf=false` 且源码是 CRLF. 另一台机器若 `autocrlf=true`, 提交会把整库行尾改写.
4. 仓库里跟踪着 `CleanSoftTissue.uproject.utf16.bak` (972B), 是历史 UTF-16 编码事故残留.

已排除的伪问题 (不要再按故障处理):

- `lib-c/Win64/Debug/Lua.dll` 与 `Lua.lib` 已入库; `Lua.Build.cs` 的 `GetConfigName()` 对 DebugGame 返回 `Debug`, 所以 DebugGame 流程在干净克隆上不缺 Lua.dll. 只有编 Release / Shipping 时才会缺 `Win64/Release/Lua.dll`.
- `Docs/Architecture/prototype_permissions.yaml` 的节点键相对 `Source/CleanSoftTissue`, 路径调整不影响权限门.
- `Config/DefaultGame.ini` 的 `+DirectoriesToAlwaysStageAsUFS=(Path="../Plugins/UnLua/Content/Script")` 是工程相对路径, 不受影响.

需在迁移时同步改 2 行的脚本 (非伪问题, 已定位):

- `Docs/Architecture/architecture_board.py`: 原先用 `SCRIPT_DIR.parent.parent` 假设 `Docs/` 与 `Source/` 同级; 迁为"仓库根 `Docs/` + 单层 `Game/`"后, 需把 `PROJECT_DIR` 指向 `REPO_DIR / "Game"`, `SOURCE_DIR` 指向 `PROJECT_DIR / "Source" / "CleanSoftTissue"`.
- `Tools/` 下的现成脚本 (`migrate_flatten.ps1`, `build.bat`, `run_editor.bat`, `run_tests.bat`, `setup_machine.bat`, `check_machine.ps1`): 工程路径统一指向仓库根下的 `Game\`.

文档分布 (插件上游文档除外, 共 47 篇 md 加 1 篇 txt 与 1 个 mdc 规则文件):

| 位置 | 数量 | 实际性质 |
| --- | --- | --- |
| 仓库根 `AGENTS.md` | 1 | AI 规则, 唯一真源 |
| 仓库根 `.codebuddy/plans/` | 1 | CodeBuddy 计划产物 |
| `Game/CleanSoftTissue/.codebuddy/plans/` | 7 | 同上, 因为 IDE 在工程目录打开过 |
| `Game/CleanSoftTissue/Source/CleanSoftTissue/.codebuddy/` | 20 md 加 1 mdc | 同上, 因为 IDE 在源码目录打开过; mdc 是"向上找 AGENTS.md"的工具规则 |
| `.workbuddy/memory/` | 11 | 旧工具 WorkBuddy 的会话记忆 |
| `.workbuddy/audit/` | 3 md 加 1 txt | 旧工具审计报告 |
| `.workbuddy/recompile_gamemode_bp.py` | 1 | 旧工具一次性调试脚本, 曾被白名单入库 |
| `Game/CleanSoftTissue/Docs/Architecture/` | 3 | 人读架构结论文档 |
| `Source/CleanSoftTissue/Private/Gameplay/Battle/Abilities/CleanSoftTissueBattleDeferredFeatures.md` | 1 | 设计备忘, 错放在源码树 |

另外 `Game/` 根有 `build_log.txt`, `_t.log`, `proc_flag.txt`, `proc_list.txt`, `build_kitswitch.log`, 均为未跟踪日志垃圾; `Game/pipeline/` 整个未入库 (本地只有 log 与 866MB `out/` 产物).

## 3. 文档四分类 (判定规则)

任何人或 AI 新增文档前, 先回答"给谁看", 再决定放哪:

| 类别 | 读者 | 位置 | 是否入库 | 判定标准 |
| --- | --- | --- | --- | --- |
| AI 规则与声明式配置 | AI 助手 | 共享底线放仓库根 `AGENTS.md`; 双端隔离规则与按需技能仅白名单放 `.agents/rules/`, `.agents/skills/`, `.codebuddy/rules/` | 入库 (白名单受控) | 违反会导致返工的硬约束, 权限门, 书写规范, 双端分工与按需工作流 |
| 人读工程文档 | 项目负责人 + AI | `Docs/` 下 (含 `Docs/GLOSSARY.md`, `Docs/Decisions/`, `Docs/grill-me/`), 必须登记进 `Docs/README.md` | 入库 | 长期有效的结论, 领域术语, 决策 (ADR), 操作手册 |
| AI 过程产物 | AI 助手自己 | 仓库外本机归档 `CleanSoftTissue_ai_archive\`, 或运行期临时目录 `.agents/handoff/` | 不入库 | 计划草稿, 审计, 会话记忆, 中间分析, 临时交接缓冲 |
| 插件上游文档 | 插件作者 | `Plugins/<插件>/README.md`, `UPSTREAM.md` | 入库, 不改 | 随插件版本走, 修改会污染上游对比 |

换算成放置动作:

- 要写"跨工具通用硬规则" -> 只改根 `AGENTS.md`.
- 要写"单端协作规则或按需技能" -> 仅允许放入白名单 `.agents/rules/`, `.agents/skills/`, `.codebuddy/rules/`, 严禁扩散到其它工具私有子目录.
- 要写"术语/决策/定稿方案/手册" -> `Docs/` 对应子目录 (`GLOSSARY.md`, `Decisions/`, `grill-me/`, `Repo/`, `Setup/`), 同一次提交里补 `Docs/README.md` 索引行. `Docs/Architecture/` 保持纯净, 只放架构看板工具与权限真源, 不混放普通文档.
- 要写"计划草稿/复盘/临时分析/交接缓冲" -> 不入库; 历史产物归档到仓库外, 运行期交接用 `.agents/handoff/` (`.gitignore` 忽略).
- `.gitignore` 对工具目录采用整体忽略加精确白名单反选: `.workbuddy/`, `.idea/`, `.vs/` 全忽略; `.agents/*` 仅放行 `rules/` 与 `skills/`; `.codebuddy/*` 仅放行 `rules/`.

## 4. 跨机一致性规则

### 4.1 引擎标识

`.uproject` 的 `EngineAssociation` 固定写别名 `CSTEngine58`, 不再写 GUID, 不再写版本号 `5.8`.

- 每台机器执行一次 `Tools\setup_machine.bat`, 它把 `HKCU\Software\Epic Games\Unreal Engine\Builds` 下的 `CSTEngine58` 指向本机源码引擎根, 并设置用户环境变量 `UE_ENGINE_DIR`.
- 该字段从此不随机器变化, 因此 `CleanSoftTissue.uproject` 可以正常入库与 diff, 历史上"提交时剔除 uproject"的约定作废.
- 为什么不用 `"5.8"`: 那只会解析到 Launcher 安装版 5.8.3, 与源码版 5.8.4 的 CompatibleChangelist 不同, 会造成 uasset 版本不兼容.
- 为什么不继续用 GUID: GUID 是每台机器注册时随机生成的, 天然无法跨机一致.

### 4.2 机器相关配置

- 仓库文件禁止出现盘符绝对路径; 引擎根一律通过 `UE_ENGINE_DIR` 或引擎别名取得.
- UnLua UBT 插件 props 的兜底改为 `$(UE_ENGINE_DIR)\Engine`. 该文件位于插件目录, 按 AGENTS.md 权限门需先获批准, 精确 diff 见 `Docs/Repo/EngineAssociationDiff.md`.
- 新增脚本一律用 `%~dp0` 或 `$PSScriptRoot` 推导自身目录, 相对自身定位仓库根.

### 4.3 换行与编码

- `.gitattributes` 增加 `* text=auto` 与二进制类型显式声明, LFS 规则前缀由 `Game/CleanSoftTissue/` 缩短为 `Game/`.
- 现有 blobs 是 CRLF, 规范化会产生一次覆盖全库的提交. 该提交单独成一个, 不与其他改动混在一起, 便于整体 `git revert`.
- `.editorconfig` 固定 UTF-8 无 BOM, 防止 `.uproject` 再次被写成 UTF-16.

### 4.4 脚本编码

- `Tools/` 下的 `.ps1` 只写 ASCII. Windows PowerShell 5.1 在文件无 BOM 时按本地代码页 (本机 GBK) 解码, 中文会变成乱码并直接引发解析错误. 实测教训: 2026-11-27 首版 `migrate_flatten.ps1` 因含中文而无法运行.
- 需要中文说明时, 写进对应的 `.md` 文档, 不写进脚本注释或字符串.
- `.bat` 同理: 只写 ASCII, 避免 `chcp` 前后编码不一致导致输出乱码.

## 5. 目录结构重组 (仓库根治理层 + 单层 `Game/` 工程层)

目标树 (迁移与阶段 2 配置落位完成后):

```
<仓库根, 用户手动改名, 例如 H:\CST>
├─ AGENTS.md                      共享 AI 底层规则真源
├─ README.md                      人读: 新机器三步开工
├─ .editorconfig  .gitattributes  .gitignore
├─ .agents/                       仅白名单入库: rules/ 与 skills/ (handoff/ 忽略)
├─ .codebuddy/                    仅白名单入库: rules/ (plans/ 等其余全部忽略)
├─ Docs/
│  ├─ README.md                   文档总索引
│  ├─ GLOSSARY.md                 全局领域术语表 (玩法 + 架构单一真源)
│  ├─ grill-me/                   大系统拷问定稿设计方案 (只放定稿, 不放过程)
│  ├─ Decisions/                  全项目决策记录 (ADR_0001~0003 及后续 ADR_0004+)
│  ├─ Repo/                       治理总纲与本目录下的执行手册
│  ├─ Setup/                      换机清单
│  ├─ Architecture/               保持纯净: 只放架构看板工具与权限真源
│  ├─ Design/                     人读设计稿 (UI 方案)
│  └─ Reference/                  专题参考
├─ Tools/                         机器初始化, 构建, 运行, 自检, 迁移与 CLI 派单脚本 (纯 ASCII)
└─ Game/                          单层包裹 UE 工程本体 (消除重复的 CleanSoftTissue 子层)
   ├─ CleanSoftTissue.uproject
   ├─ Config/  Content/  Plugins/  Source/  Scripts/
   └─ (Binaries / Intermediate / Saved / DerivedDataCache / .vs / *.sln 均留在此层, 不脏仓库根)
```

迁移原则:

- 用 `git mv` 移动, 保留历史与 LFS 指针; 不复制重建.
- 迁移只动路径与规则, 不碰 `Content` 内容, 不碰游戏逻辑.
- `Docs/` 与 `Tools/` 上提到仓库根; UE 工程本体 (`CleanSoftTissue.uproject`, `Config/`, `Content/`, `Plugins/`, `Source/`, `Scripts/`) 从 `Game/CleanSoftTissue/` 上移一级到单层 `Game/`.
- `Binaries`, `Intermediate`, `Saved`, `DerivedDataCache`, `.vs`, `.idea` 属本地产物, 随工程留在 `Game/` 下且不入库; 迁移后执行一次干净构建.
- 名字里重复的 `CleanSoftTissue` 只剩工程名一处 (`.uproject` 与模块名必须保留, 改名会牵动模块, Target, Lua 路径, 收益为零风险极高).
- 多 Agent 规则/脚本与 `grill-with-docs` 技能 (`.agents/rules/`, `.agents/skills/`, `.codebuddy/rules/`, `Tools/Invoke-CodeBuddy.ps1`, `Docs/GLOSSARY.md`) 统一在目录重组完成后按目标树一次性落位, 避免迁移前重复改路径.

## 6. 执行顺序 (人工确认后)

顺序不可颠倒, 后一步依赖前一步的产物:

1. 归档 AI 产物: `Tools\archive_ai_docs.ps1` (默认演练, 加 `-Execute` 才动). 把 `.codebuddy/`, `.workbuddy/` 整目录移动到仓库根同级的 `CleanSoftTissue_ai_archive\<时间戳>\` (可用 `-ArchiveRoot` 指定别处), 然后移出版本控制.
   必须先做, 否则目录重组时仓库根 `.codebuddy` 与工程内 `.codebuddy` 会冲突.
2. 引擎解耦: 跑 `Tools\setup_machine.bat`, 按 `Docs/Repo/EngineAssociationDiff.md` 改 `.uproject`; 插件 props 需单独批准后改.
3. 目录重组 (执行前先将 `Tools/` 脚本与 `architecture_board.py` 适配到单层 `Game/` 目标): `Tools\migrate_flatten.ps1` (默认演练) 校验将上提到仓库根的 `Docs/`/`Tools/` 与将上移到 `Game/` 的 UE 工程条目; 确认后 `-Execute`, 脚本自动建回滚分支.
4. 规则与脚本落位: 改写 `.gitignore` (含 `Game/` 前缀与工具目录白名单反选), `.gitattributes` (`Game/` 前缀), `AGENTS.md` 路径前缀 (`Game/Source/...`, `Docs/...`), `Game/Scripts/gen_monster_csv.py` 的上溯层级, `Docs/Architecture/architecture_board.py` 的 `PROJECT_DIR` -> `REPO_DIR / "Game"`; 删除 `CleanSoftTissue.uproject.utf16.bak`; 将现存 `Docs/Architecture/` 中的 3 篇非看板方案文档迁入 `Docs/grill-me/`.
5. 行尾规范化: 单独一次提交 `git add --renormalize .`.
6. 干净构建验证: `Tools\build.bat`, 通过后 `Tools\run_editor.bat` 打开工程.
7. 自检: `Tools\check_machine.ps1`, 全 PASS 后推送.
8. 外层文件夹改名 (纯文件系统操作, 用户手动): 关闭 IDE 与编辑器, 把仓库目录改成目标名 (如 `H:\CST`), 重新打开工作区.
9. 阶段 2 协作与技能落位 (目录重组验收通过后): 按 `Plan_AntigravityToCodeBuddyDelegation.md` 在最终目录创建 `.agents/rules/delegate-to-codebuddy.md`, `.agents/skills/grill-with-docs/SKILL.md`, `.codebuddy/rules/headless-delegation.md`, `Tools/Invoke-CodeBuddy.ps1`, 初始 `Docs/GLOSSARY.md`, 并为 `Tools/check_machine.ps1` 增加可选 `codebuddy.cmd` 检测.

每步之间单独提交, 提交信息以 `chore(repo):` 前缀开头, 便于整段 revert.

## 7. 回滚

- 目录重组脚本执行前自动创建分支 `backup/pre-flatten-<时间戳>` 并打 tag, 回滚即 `git checkout <tag>` 后重建工作区.
- 行尾规范化提交单独存在, 回滚用 `git revert <sha>`, 不使用 `git reset --hard`.
- 引擎标识改动只涉及两个文件, 回滚即恢复两行文本; 已注册的注册表值与 `UE_ENGINE_DIR` 属本机环境, 不影响仓库.
- 迁移过程中若 `git status` 出现预期外的大面积删除, 立即停止并执行 `git checkout -- .` 后回到本手册第 6 节第一条重来.

## 8. 验收标准

- 在一台从未克隆过的机器上, 只需: 装引擎与 VS, 装 git-lfs, `git clone`, 跑 `Tools\setup_machine.bat`, 跑 `Tools\build.bat`, 双击 `Game\CleanSoftTissue.uproject` 能打开. 全程无需手改任何仓库文件.
- `git status` 在打开并关闭编辑器后保持干净, `Game\CleanSoftTissue.uproject` 不再被改写.
- `Tools\check_machine.ps1` 输出全部 PASS: 无盘符路径, 别名已注册, 别名取值与 `Game\CleanSoftTissue.uproject` 一致, LFS 完整, 无 UTF-16 文件.
- 仓库根下只保留单层 `Game/` 包裹 UE 工程 (不再出现 `Game/CleanSoftTissue/` 嵌套); 仓库根下只有 `Docs/`, `Tools/`, `Game/` 与少量配置文件; `Docs/Architecture/` 内只剩架构看板工具与权限数据; 仓库内不再有 `.workbuddy/` 与任何 AI 过程产物.
- 任一 AI 工具打开工作区根时, 工具目录仅跟踪白名单声明式配置 (`.agents/rules/`, `.agents/skills/`, `.codebuddy/rules/`), 其余过程文件自动被忽略.

## 9. 不做什么

- 不改引擎版本, 不切 Launcher 版, 不动 `Binaries` 与 `DDC` 的忽略策略.
- 不清洗 `.git` 历史 (740MB 现状保留); 若要瘦身另立方案.
- 不改游戏逻辑, 不改 `Base/Support`, 不改插件源码; 唯一涉及插件的改动是 UBT props 一行, 且需单独批准.
- 不把 AI 过程产物 (`plans/`, `memory/`, `audit/`, `handoff/`) 放进入库白名单; 不在 `Docs/Architecture/` 混放非看板工具文档; 不在扁平化完成前提前落位多 Agent 路径配置.
