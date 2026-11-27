# ADR 0001: 消除重复嵌套, 保留单层 Game/ 包裹 UE 工程

> 记录时间: 2026-11-27. 读者: 人 + AI. 状态: 已定.

## 背景

当前路径连续出现三层同名: `H:\CleanSoftTissue\CleanSoftTissue\Game\CleanSoftTissue`. 三层里只有最后一层是 UE 工程, 前两层是外层文件夹与仓库根. 由此产生四类实际损耗:

- `.gitignore` 与 `.gitattributes` 的每条规则都要带两级前缀 `Game/CleanSoftTissue/`, 规则一改就要全表检查.
- 脚本需要写 `..\..` 这类"上两层"假设. `Scripts/gen_monster_csv.py` 已经踩中, 换层级就静默算错根目录.
- 同一个 AI 工具的计划目录出现了三份: 仓库根, 工程根, 源码根各一套, 因为 IDE 在不同层级打开过工作区.
- 人找文件要判断"这个 Docs 是仓库的还是工程的"这类无意义问题.

与此同时, UE 工程在日常开发与编译时会在 `.uproject` 同级生成大量本地产物 (`Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/`, `.vs/`, `.idea/`, `*.sln`). 若把 UE 工程直接摊平到仓库根, 会把仓库级文档与工具目录淹没在大量引擎缓存目录中.

## 决策

消除 `Game/CleanSoftTissue/` 中的重复子层, 仓库采用"仓库根治理层 + 单层 `Game/` 工程层"的二元结构:

- 仓库级内容 (`AGENTS.md`, `Docs/`, `Tools/`, `.agents/`, `.codebuddy/`, `.gitignore`, `.gitattributes`, `.editorconfig`) 全部放在仓库根.
- UE 工程本体 (`CleanSoftTissue.uproject`, `Config/`, `Content/`, `Plugins/`, `Source/`, `Scripts/`) 用 `git mv` 上移一级到单层 `Game/` 下 (`Game/CleanSoftTissue.uproject`).
- UE 编译与运行产物 (`Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/`, `.vs/`, `.idea/`, `*.sln`) 全部留在 `Game/` 内, 不污染仓库根.
- 外层文件夹名由用户在迁移最后一步手动改短 (例如 `H:\CST`), 最终路径为 `H:\CST\Game\CleanSoftTissue.uproject`.

## 理由

- 仓库根极度清爽: 只有 `AGENTS.md`, `Docs/`, `Tools/`, `.agents/`, `.codebuddy/`, `Game/` 少数顶级目录, 人与 AI 一眼分清"治理/文档/工具层"与"UE 工程本体".
- 彻底消灭三层同名嵌套 (`H:\CleanSoftTissue\CleanSoftTissue\Game\CleanSoftTissue` -> `H:\CST\Game\CleanSoftTissue.uproject`).
- `git mv` 只改 tree 条目, 不重写 blob; LFS 对象按内容 oid 索引, 路径变化不重复上传.
- 工程名 `CleanSoftTissue` 继续保留 (模块名, Target 名, Lua 映射目录名与 `.uproject` 文件名不变), 零引擎风险.

## 后果

- 一次性成本: 跟踪文件重命名 (`Game/CleanSoftTissue/*` -> `Docs/`, `Tools/` 到仓库根, 其余 UE 工程内容到 `Game/`), 一次干净构建.
- `.gitignore` 与 `.gitattributes` 前缀由 `Game/CleanSoftTissue/` 缩短为 `Game/`.
- 脚本与看板适配 (阶段 1 执行迁移前需先同步调整):
  - `Tools/` 下现有脚本 (`migrate_flatten.ps1`, `build.bat`, `run_editor.bat`, `run_tests.bat`, `setup_machine.bat`, `check_machine.ps1`) 将工程根指向 `Game/`.
  - `Docs/Architecture/architecture_board.py` 将 `SOURCE_DIR` 指向 `REPO_DIR / "Game" / "Source" / "CleanSoftTissue"` (原按 `SCRIPT_DIR.parent.parent` 假设 `Docs/` 与 `Source/` 同级, 需改 2 行).
  - `Config/DefaultGame.ini` 的 `../Plugins/UnLua/Content/Script` 相对 UE 工程目录, 不受影响.
  - `Docs/Architecture/prototype_permissions.yaml` 的节点键相对 `Source/CleanSoftTissue`, 不受影响.
- `Game/pipeline/` (未入库, 含 866MB 产物) 与 `Game/` 根的日志垃圾不参与迁移, 迁移前由用户移走或删除.

## 被否方案

- 仓库根与 UE 工程根彻底合并 (取消 `Game/`): 虽省去 2 行看板脚本适配与 `Game/` 短前缀, 但 `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/`, `*.sln` 会直接铺满仓库根, 降低仓库顶层可读性.
- 只改外层文件夹名: 仍保留 `Game/CleanSoftTissue/` 两层嵌套, 未解决核心问题.
- 保留 `Game/` 但重命名工程目录/模块名: 牵动模块, Target, Lua 路径与 `DefaultEngine.ini`, 风险远大于收益.
