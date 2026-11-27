# 目录重组执行手册 (仓库根治理层 + 单层 `Game/`)

> 记录时间: 2026-11-27. 读者: 人. 状态: 待执行 (执行前需将 `Tools/` 脚本与 `architecture_board.py` 适配到单层 `Game/` 目标).
> 脚本: `Tools\migrate_flatten.ps1` (默认演练). 依据: `Docs/Decisions/ADR_0001_单层Game包裹UE工程.md`.
> 路径相对仓库根; 迁移前 `Tools\` 位于 `Game/CleanSoftTissue\Tools\`.

## 0. 前置条件 (缺一不可)

1. `Tools\archive_ai_docs.ps1 -Execute` 已执行并已提交. 否则仓库根 `.codebuddy` 与工程内 `.codebuddy` 在合并时冲突, 脚本会直接中止.
2. `Tools/` 下现有脚本 (`migrate_flatten.ps1`, `build.bat`, `run_editor.bat`, `run_tests.bat`, `setup_machine.bat`, `check_machine.ps1`) 已更新为单层 `Game/` 目标布局 (不再将 UE 工程上提到仓库根).
3. UE 编辑器, Visual Studio, Rider 全部关闭. `Binaries` 与 `Intermediate` 被占用时 `git mv` 会失败.
4. `git status` 干净. 有未提交改动时脚本拒绝执行 (除非显式 `-AllowDirty`).
5. 明确这台机器上 `H:\CleanSoftTissue\CleanSoftTissue` 之外没有别的东西在用该工程路径.

检查占用进程:

```powershell
Get-Process UnrealEditor*, devenv, rider64 -ErrorAction SilentlyContinue
```

## 1. 演练

```powershell
powershell -ExecutionPolicy Bypass -File Tools\migrate_flatten.ps1
```

期望输出关键行:

- `Nesting : Game/CleanSoftTissue`
- `To move: 24 entries, 7464 tracked files` (数字以当次为准)
- `Rule rewrites` 表中 `.gitignore`, `.gitattributes`, `AGENTS.md`, `Scripts/gen_monster_csv.py` 的命中次数均大于 0
- `[WARN] Leftover outside the project directory: pipeline, __pycache__, build_log.txt ...`
- 无 `[FAIL]`

`Leftover` 是 `Game\` 下的非工程内容, 脚本不碰. 里面有 `pipeline\out` (866MB 美术产物) 与若干日志. 处理建议:

- `Game\pipeline\out` 是美术管线输出, 与 `Content\Art` 下的入库副本内容重复. 迁移前把它移到仓库外 (例如 `H:\pipeline_out`), 或确认可丢弃后删除.
- `build_log.txt`, `_t.log`, `proc_flag.txt`, `proc_list.txt`, `build_kitswitch.log` 直接删除.
- `__pycache__` 直接删除.

## 2. 执行

```powershell
powershell -ExecutionPolicy Bypass -File Tools\migrate_flatten.ps1 -Execute
```

脚本会做六件事, 每步失败即中止:

1. 创建回滚点: 分支 `backup/pre-flatten-<时间戳>` 与同名 tag.
2. 将 `Docs/`, `Tools/`, `.editorconfig` 移动到仓库根; 将 `Game/CleanSoftTissue/` 下的 UE 工程本体 (`CleanSoftTissue.uproject`, `Config/`, `Content/`, `Plugins/`, `Source/`, `Scripts/` 及未跟踪的 `Binaries`, `Intermediate`, `Saved`, `.vs`, `.idea`, `*.sln`) 上移一级到单层 `Game/`.
3. 改写规则前缀: `.gitignore` / `.gitattributes` 的 `Game/CleanSoftTissue/` 前缀缩为 `Game/` (并补全工具目录白名单反选); `AGENTS.md` 对应更新路径前缀 (`Game/Source/...`, `Docs/...`); `Game/Scripts/gen_monster_csv.py` 的根目录上溯层级同步修正; `Docs/Architecture/architecture_board.py` 将 `PROJECT_DIR` 指向 `REPO_DIR / "Game"`.
4. 删除 `Game/CleanSoftTissue.uproject.utf16.bak` (原路径的残留备份).
5. `git add -A` 暂存全部变化 (不提交).
6. 打印后续命令.

## 3. 执行后校验

```powershell
git status --short | Measure-Object -Line
Test-Path Game\CleanSoftTissue               # 必须 False
Test-Path Game\CleanSoftTissue.uproject      # 必须 True
Test-Path Docs\Repo\RepoGovernance.md        # 必须 True
Test-Path Tools\build.bat                    # 必须 True
Select-String -Path .gitignore,.gitattributes,AGENTS.md -Pattern 'Game/CleanSoftTissue'   # 必须无输出
python Docs\Architecture\architecture_board.py                                            # 必须正常生成看板
```

`git status` 会出现大量 `R` (rename) 记录, 属正常. `Game/Content` 下 6542 个 LFS 文件会被识别为重命名, 不会重复上传.

## 4. 提交与验证

```powershell
git commit -m "chore(repo): flatten nested layout into repo root + single Game/ layer"
Tools\build.bat
Tools\run_editor.bat
```

首次构建会全量重编 (`Intermediate` 路径变了), 耗时较长属正常. 打开编辑器后关闭, 确认 `git status` 仍然干净.

构建通过后还需一步人工收尾: 按 `Docs/Repo/RepoGovernance.md` 第 4 节重写 `AGENTS.md` 的"多机同步"章节. 旧章节写的是"机器相关配置二选一, 模板入库或环境变量", 新章节应直接写明: 引擎标识固定为别名 `CSTEngine58`, 新机器跑 `Tools\setup_machine.bat`, 提交前跑 `Tools\check_machine.ps1`. 同时删掉"提交时剔除 uproject"这类临时约定.

## 5. 外层文件夹改名 (最后一步, 手动)

目录重组提交完成并验证通过后, 才改外层文件夹名. 改名会让当前 IDE 工作区失效, 因此放在最后:

1. 关闭 IDE 与编辑器.
2. 把 `H:\CleanSoftTissue\CleanSoftTissue` 改成目标名, 例如 `H:\CST`.
3. 重新打开工作区, 工程路径变为 `H:\CST\Game\CleanSoftTissue.uproject`.
4. 检查 `UE_ENGINE_DIR` 与引擎别名不受影响 (它们指向引擎, 与工程路径无关).
5. 旧 `.git` 里的历史路径无需处理, Git 记录的是相对路径.

## 6. 回滚

迁移提交之前:

```powershell
git reset                      # 撤销暂存
git checkout -- .
```

迁移提交之后 (任一阶段出错):

```powershell
git checkout backup/pre-flatten-<时间戳>
```

或对已推送的提交:

```powershell
git revert <commit>
```

不要用 `git reset --hard` 回退已推送的提交.

## 7. 常见失败

| 现象 | 原因 | 处理 |
| --- | --- | --- |
| `[FAIL] Target already exists for: .codebuddy` | 归档未做或未提交 | 先跑 `Tools\archive_ai_docs.ps1 -Execute` 并提交 |
| `git mv failed` 且提示文件被占用 | 编辑器或 VS 正在运行 | 关闭进程后重跑; 已部分移动时先 `git status` 观察, 必要时按第 6 节回滚 |
| 移动后编辑器提示模块缺失 | `Intermediate` 变了 | 跑 `Tools\build.bat` 全量重编 |
| 迁移后 `git status` 仍有未跟踪的 `Game/Binaries` 等 | `.gitignore` 前缀改写遗漏 | 检查 `.gitignore` 是否已把 `Game/CleanSoftTissue/` 改为 `Game/` |
| `architecture_board.py` 报路径错误 | 未按单层 `Game/` 更新 `PROJECT_DIR` | 确认 `PROJECT_DIR = SCRIPT_DIR.parent.parent / "Game"` 后重跑 |
