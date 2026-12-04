local M = {}

function M.Initialize()
    --日志统一走Support/CleanSoftTissueLogLibrary：参数 = （流程，级别，文本）, Core=0, Info=0
    UE.UCleanSoftTissueLogLibrary.Log(0, 0, "MainEntry::Initialize: UnLua initialized")

    --玩法调度已统一到C++ ScenarioSubsystem（GameMode启动进Default, Tick驱动）,
    --Lua侧不再有dispatcher；各WBP的同名Lua由UnLua ByPackage自动绑定，
    --玩法可选扩展由GameplayScenarioBase按模块路径require.
end

return M
