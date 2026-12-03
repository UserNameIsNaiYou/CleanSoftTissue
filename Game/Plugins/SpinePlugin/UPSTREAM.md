# SpinePlugin 插件上游信息（vendored 压平记录）

- 上游仓库: https://github.com/EsotericSoftware/spine-runtimes.git
- 上游分支: 4.3
- 压平时的上游基线: d913caab6ead0a4c9165548bb9dfa4bd35cdd331
- 压平日期: 2026-11-19

安装方式与官方 `spine-ue/setup.bat` 一致：
1. 复制 `spine-ue/Plugins/SpinePlugin/` 至本目录；
2. 复制 `spine-cpp/include` 与 `spine-cpp/src` 至 `Source/SpinePlugin/Public/spine-cpp/`；
3. 复制 `spine-ue/LICENSE` 至本目录。

本地补丁记录：
1. `Source/SpinePlugin/SpinePlugin.Build.cs`：新增 `bUseUnity = false;`。原因：UE 5.8 的 `ParticleSystemComponent.h` 定义了全局 `EventData`，与 Unity Build 合并后的 `spine-cpp/src/spine/Event.cpp` 中 `using namespace spine;` 产生 `error C2872` 符号歧义；关闭本模块 Unity 合并后 `spine-cpp` 源码保持 100% 原始无改动。
2. `Source/SpinePlugin/Public/SpineSkeletonAnimationComponent.h` 与 `Source/SpinePlugin/Private/SpineSkeletonAnimationComponent.cpp` (备份位于 `Backup_Upstream43/*.bak`, 不参与 UBT/UHT 扫描):
   - 移除 `SetAnimation` 与 `AddAnimation` 中破坏 `EventQueue::drain()` 重入锁的 `disableQueue()` / `enableQueue()`.
   - 修复 `DisposeState()` 销毁 `state` 前未置空 `UTrackEntry` 内部指针及原生轨道追踪字段的问题.
   - 修复 `BeginPlay()` 在已存在活跃轨道 0 时误清空在播轨道记录的问题.
   - 在 `USpineSkeletonAnimationComponent` 新增零 `UTrackEntry` 分配的 C++ 原生单轨播放接口 `PlayNativeAnimation`, `HasLoadedAnimation(FName)` 及纯 C++ 委托 `OnNativeAnimationFinished`, `OnNativeAnimationEvent` (含 `EventType_Interrupt` 打断结算).
   - 一键还原命令 (PowerShell):
     ```powershell
     Copy-Item "Game/Plugins/SpinePlugin/Backup_Upstream43/SpineSkeletonAnimationComponent.h.bak" "Game/Plugins/SpinePlugin/Source/SpinePlugin/Public/SpineSkeletonAnimationComponent.h" -Force
     Copy-Item "Game/Plugins/SpinePlugin/Backup_Upstream43/SpineSkeletonAnimationComponent.cpp.bak" "Game/Plugins/SpinePlugin/Source/SpinePlugin/Private/SpineSkeletonAnimationComponent.cpp" -Force
     ```
