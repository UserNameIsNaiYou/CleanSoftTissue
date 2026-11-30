# 新机器开工清单

> 记录时间: 2026-11-27. 读者: 人. 状态: 生效.
> 前置: Windows 10/11 x64, UE 5.8 源码版已按 `Engine\Build\BatchFiles\Build.bat` 可用的方式放好, 已装 VS2022 含 C++ 工具链, 已装 Git 与 Git LFS.
> 路径相对仓库根; 目录扁平化迁移完成前, `Tools\` 位于 `Game/CleanSoftTissue\Tools\`.

## 三步

### 1. 注册引擎别名与环境变量 (每台机器一次)

```bat
Tools\setup_machine.bat "D:\Path\To\UnrealEngine"
```

引擎根是"包含 `Engine\` 的那一层", 不是 `Engine` 目录本身. 脚本做四件事:

- 校验目标下存在 `Engine\Build\BatchFiles\Build.bat`.
- 在 `HKCU\Software\Epic Games\Unreal Engine\Builds` 写入 `CSTEngine58` = 该路径.
- 设置用户环境变量 `UE_ENGINE_DIR` = 该路径.
- 校验 git-lfs 存在, 校验 `.uproject` 已引用别名.

已有 `UE_ENGINE_DIR` 的机器可省略参数, 直接 `Tools\setup_machine.bat`.

### 2. 构建

新开一个终端 (让 `UE_ENGINE_DIR` 生效), 然后:

```bat
Tools\build.bat
```

固定目标 `CleanSoftTissueEditor Win64 DebugGame`. 首次构建会顺带编译 UBT 插件与项目模块, 耗时较长. 脚本自行用 `vswhere` 定位 MSVC 并修正 `VCTargetsPath` (缺尾反斜杠会触发 MSB4019).

### 3. 自检并打开

```bat
powershell -ExecutionPolicy Bypass -File Tools\check_machine.ps1
Tools\run_editor.bat
```

`check_machine.ps1` 全部 PASS 再开工. 双击 `Game\CleanSoftTissue.uproject` 也应能直接打开, 且关闭后 `git status` 保持干净.

### 4. (可选) 多 Agent CLI 检查

若本机需要使用反重力通过 CLI 单向派单给 CodeBuddy:

```bat
codebuddy.cmd --version
```

- 确认 CodeBuddy CLI 已安装并在 `PATH` 中, 且已在本机完成账号登录.
- Windows 下统一调用 `codebuddy.cmd` (或通过 `Tools\Invoke-CodeBuddy.ps1`), 避免直接执行 `codebuddy` 触发 PowerShell 执行策略拦截 `codebuddy.ps1`.
- 无需额外同步配置: `.agents/rules/`, `.agents/skills/`, `.codebuddy/rules/` 与 `Tools\Invoke-CodeBuddy.ps1` 均随 Git 同步, 长任务临时目录 `.agents/handoff/` 首次派单时自动创建.

## 失败排查表

| 现象 | 原因 | 处理 |
| --- | --- | --- |
| 双击 `.uproject` 弹出"选择引擎版本" | 别名未注册, 或 `.uproject` 里不是 `CSTEngine58` | 重跑 `Tools\setup_machine.bat`; 查 `reg query "HKCU\Software\Epic Games\Unreal Engine\Builds" /v CSTEngine58` |
| 打开后提示模块缺失, 要重新编译 | `Binaries` 未随克隆生成, 属正常 | 跑 `Tools\build.bat` |
| UBT 报 `invalid start of value` | `.uproject` 或 `Build.cs` 被写成 UTF-16 | 存成 UTF-8 无 BOM; `.editorconfig` 已约束编辑器 |
| UBT 报 MSB4019 找不到 `Microsoft.Cpp.Default.props` | `VCTargetsPath` 缺尾反斜杠 | 用 `Tools\build.bat`, 它按 vswhere 结果重设 |
| 链接期报 `Lua.dll` 相关错误, 且构建目标是 Release | `Win64/Release/Lua.dll` 未入库 | 项目只用 DebugGame, 切回 DebugGame; 确需 Release 时用 CMake 生成 |
| 命令行跑测试秒退且日志为空 | 用了 `UnrealEditor-Cmd.exe` 或没设 `UE_SKIP_UBT_SDK_SETUP=1` | 用 `Tools\run_tests.bat` |
| `git status` 里 `.uproject` 总是被改 | 别名失效, UE 回写成本机 GUID | 修别名; 不要提交该改动 |
| LFS 资源是 130 字节的指针文本 | 未装 git-lfs 或未 `git lfs pull` | `git lfs install` 后 `git lfs pull` |
| 大量文件显示整篇修改, 但内容没变 | 行尾被另一台机器改写 | 统一用 `.gitattributes` 的 `text=auto`; 不要手动改 `core.autocrlf` |
| 运行 `codebuddy` 报 `PSSecurityException` / `running scripts is disabled` | Windows PowerShell 执行策略拦截了全局 npm 的 `codebuddy.ps1` | 改用 `codebuddy.cmd` 或统一通过 `Tools\Invoke-CodeBuddy.ps1` 调用 |

## 环境基准 (2026-11-27, 主开发机)

- 源码引擎: `H:\UnrealEngine-dev-5.8\UnrealEngine-dev-5.8`, Build.version 5.8.4.
- 该引擎只构建了 DebugGame 编辑器: 目录内只有 `UnrealEditor-Win64-DebugGame.exe` 与 `UnrealEditor-Win64-DebugGame-Cmd.exe`.
- VS2022 安装在 `G:\VisualStudio`; 脚本按 vswhere 自动定位, 不写死盘符.
- Python: `C:\Users\Administrator\AppData\Local\Programs\Python\Python38\python.exe` (看板与 `Scripts/*.py` 用).

## 不允许的做法

- 不要为了打开工程而手改 `.uproject` 的 `EngineAssociation`. 该字段是跨机一致性的关键.
- 不要在仓库里写盘符绝对路径. 引擎路径一律取 `UE_ENGINE_DIR`.
- 不要切换 Launcher 安装版 5.8.3 编译. 与源码版 5.8.4 的 CompatibleChangelist 不同, 会造成 uasset 版本不兼容.
- 不要再新装 `Game\CleanSoftTissue` 这类重复嵌套层. 仓库根放 `Docs\` 与 `Tools\`, UE 工程本体固定收拢在单层 `Game\` 下.
