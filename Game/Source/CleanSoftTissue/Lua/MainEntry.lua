local M = {}

function M.Initialize()
    -- 日志统一走 Support/CleanSoftTissueLogLibrary: 参数 = (流程, 级别, 文本), Core=0, Info=0
    UE.UCleanSoftTissueLogLibrary.Log(0, 0, "MainEntry::Initialize: UnLua initialized")

    -- 玩法调度已统一到 C++ ScenarioSubsystem(GameMode 启动进 Default, Tick 驱动),
    -- Lua 侧不再有 dispatcher; 各 WBP 的同名 Lua 由 UnLua ByPackage 自动绑定,
    -- 玩法可选扩展由 GameplayScenarioBase 按模块路径 require.
end

return M
