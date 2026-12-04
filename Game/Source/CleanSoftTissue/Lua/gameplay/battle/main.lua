--Battle玩法可选扩展（C++ ACleanSoftTissueScenarioBattle经GameplayScenarioBase require）.
--本模块只留玩法辅助扩展点（演出参数微调，临时数据注入等）。
--契约：Enter / Tick(Dt) / Exit(Reason) 都可选；Lua报错只记日志，不阻断C++核心流程。
local M = {}

local LV_INFO = 0

local function Say(Level, Text)
    UE.UCleanSoftTissueLogLibrary.Log(2, Level, Text)
end

function M.Enter()
    Say(LV_INFO, "Gameplay.Battle::Enter: battle scenario lua extension ready")
end

function M.Tick(Dt)
    --战斗辅助逻辑放这里（当前为空实现；战斗驱动见C++ ACleanSoftTissueScenarioBattle::OnTick）
end

function M.Exit(Reason)
    Say(LV_INFO, string.format("Gameplay.Battle::Exit: reason=%s", tostring(Reason)))
end

return M
