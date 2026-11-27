# UnrealMCP 插件上游信息（vendored 压平记录）

- 上游仓库: https://github.com/kvick-games/UnrealMCP.git
- 压平时的上游基线: f989d0e77a4bae68c0dfc92bbcaf24ceefd06efb
- 压平日期: 2026-10-12

本目录原为上游仓库的克隆（内嵌 .git）。为让整个项目可作为一个仓库同步，已将 .git 移除、文件原样并入主仓库（含当时未提交的 3 个本地修改：MCP/unreal_mcp_bridge.py、Source/UnrealMCP/Private/UnrealMCP.cpp、Source/UnrealMCP/Public/UnrealMCP.h，这些是本项目的本地补丁）。

如需对齐上游：git diff 对比上述三个文件；上游历史见 URL。
