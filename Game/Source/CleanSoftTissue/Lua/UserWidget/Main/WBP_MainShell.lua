--UserWidget/Main/WBP_MainShell.lua - 主壳：进场景即拉起寻道挂机挂机页
local M = UnLua.Class()
local UI = require "common.ui"

local S = {
    bBound = false,
}

local function Bind(self)
    if S.bBound then
        return
    end
    S.bBound = true

    --主壳不再承载旧子页，进入即切到寻道挂机挂机页
    local uiSubsystem = UE.UCleanSoftTissueUISubsystem.Get(self)
    if uiSubsystem then
        uiSubsystem:ShowUI("XunDaoHud")
    end
end

function M:Construct()
    Bind(self)
end

function M:Destruct()
    S.bBound = false
end

return M
