-- UnLua 引导壳: Content/Script 仅保留此文件, 勿新增任何脚本.
-- 真源码在 Source/CleanSoftTissue/Lua/(PackagePath 首位指向该目录, UnLua 按相对 uproject 的模式取文件).
-- 改 Lua 只改 Source 侧, 改完即热重载生效; 本文件只在 UnLua 脚本根机制变化时才需要动.
UnLua.PackagePath = "Source/CleanSoftTissue/Lua/?.lua;Plugins/UnLua/Content/Script/?.lua"
return require("MainEntry")
