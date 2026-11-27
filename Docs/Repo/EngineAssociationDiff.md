# 引擎标识改动精确 diff

> 记录时间: 2026-11-27. 读者: 人. 状态: 待批准.
> 依据: `Docs/Decisions/ADR_0002_引擎固定别名.md`. 机器初始化脚本: `Tools\setup_machine.bat`.
> 路径说明: 下文文件路径相对 UE 工程目录 (目录重组前位于 `Game/CleanSoftTissue/`, 重组后位于单层 `Game/`).
> 本文只给待改内容, 不落盘. 两处改动都要你批准后才动手, 第二处属插件目录, 按 AGENTS.md 权限门必须单独批准.

## 1. `CleanSoftTissue.uproject` (工程根, 非插件目录)

当前工作区内容:

```json
	"EngineAssociation": "{660A8A15-4918-6E87-4B03-0194E597BB03}",
```

HEAD 提交里的内容 (另一台机器):

```json
	"EngineAssociation": "{7D988B41-4A30-6B72-8835-4ABC1C723775}",
```

改成:

```json
	"EngineAssociation": "CSTEngine58",
```

说明:

- 该字段从此与本机引擎安装位置无关, 两台机器看到同一行文本, 不再互相改写.
- 历史上的"提交前把 uproject 从暂存区剔除"约定随之作废, 该文件可以正常入库.
- 本机注册表需要先有 `CSTEngine58` 这条值, 由 `Tools\setup_machine.bat` 写入; 未注册时双击工程会提示找不到引擎, 属预期.

## 2. `Plugins/UnLua/Source/UnLuaDefaultParamCollectorUbtPlugin/UnLuaDefaultParamCollectorUbtPlugin.ubtplugin.csproj.props` (插件目录, 需批准)

当前内容:

```xml
	<PropertyGroup>
		<EngineDir Condition="'$(EngineDir)' == ''">H:\UnrealEngine-dev-5.8\UnrealEngine-dev-5.8\Engine</EngineDir>
	</PropertyGroup>
```

改成:

```xml
	<PropertyGroup>
		<EngineDir Condition="'$(EngineDir)' == ''">$(UE_ENGINE_DIR)\Engine</EngineDir>
	</PropertyGroup>
```

说明:

- 该值是兜底, 只在调用方没有传入 `EngineDir` 时生效; UBT 正常构建会自己传入, 因此改动不影响正常构建路径.
- 兜底一旦被触发, 原值会让另一台机器指向不存在的 `H:\UnrealEngine-dev-5.8\...`, 直接编译失败.
- 依赖 `UE_ENGINE_DIR` 用户环境变量, 由 `Tools\setup_machine.bat` 设置; 设置后需要新开终端才可见.
- 若你不希望改插件目录, 替代方案是把这行兜底整个删掉 (`Condition` 保留会更好, 但删掉后兜底为空, 触发时同样失败). 推荐改环境变量版本.

## 3. 批准格式

按 AGENTS.md 的批准协议, 需要你明确写出以下三项, 缺一项我会先问:

- 节点或文件: `CleanSoftTissue.uproject` / `Plugins/UnLua/.../*.props`
- 允许改动的行为范围: 只改 `EngineAssociation` 一行 / 只改 `EngineDir` 一行
- 一次性或长期: 一次性

## 4. 改动后的验证

```powershell
reg query "HKCU\Software\Epic Games\Unreal Engine\Builds" /v CSTEngine58
powershell -ExecutionPolicy Bypass -File Tools\check_machine.ps1 -Quick
Tools\build.bat
```

期望:

- `check_machine.ps1` 的三条 FAIL (uproject 是 GUID, 别名未注册, props 硬编码路径) 全部转为 PASS.
- `Tools\build.bat` 编译通过.
- 双击 `.uproject` 能直接打开; 关闭后 `git status` 不出现 `.uproject` 被修改.

## 5. 回滚

两处都是一行文本, 回滚即恢复原值:

```powershell
git checkout -- CleanSoftTissue.uproject
git checkout -- Plugins/UnLua/Source/UnLuaDefaultParamCollectorUbtPlugin/UnLuaDefaultParamCollectorUbtPlugin.ubtplugin.csproj.props
```

注册表与环境变量属本机环境, 不影响仓库; 需要清理时执行:

```powershell
reg delete "HKCU\Software\Epic Games\Unreal Engine\Builds" /v CSTEngine58 /f
```
