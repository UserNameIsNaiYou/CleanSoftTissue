-- UserWidget/Main/WBP_MainShell.lua - Hallmark v2.0 宋院宣卷主壳(全宽直入PageBattlePrep)
local M = UnLua.Class()
local UI = require "common.ui"
local PageBattlePrep = require "UserWidget.Main.PageBattlePrep"

local S = {
    bBound = false,
}
local Refs = {}

local function ActivateBattlePrep()
    UI.Show(Refs.PageBattlePrep, true)
    UI.SetText(Refs.HdrChop, "论剑")
    UI.SetText(Refs.HdrTitle, "寒潭论剑 / 演武布阵台")
    UI.SetText(Refs.HdrSub, "携 1 只灵宠与 1 门主动招式, 任意搭配心法秘术, 择定强敌后即可开战")
    PageBattlePrep.Refresh()
end

local function Bind(self)
    if S.bBound then return end
    S.bBound = true

    Refs = {
        HdrTitle = UI.W(self, "Txt_HdrTitle"),
        HdrChop = UI.W(self, "Txt_HdrChop"),
        HdrSub = UI.W(self, "Txt_HdrSub"),
        PageBattlePrep = UI.W(self, "Page_BattlePrep"),
    }

    PageBattlePrep.Bind(self)
end

function M:Construct()
    UI.EnableWidgetTick(self)
    Bind(self)
    UI.RequestedMainTab = nil
    ActivateBattlePrep()
end

function M:Tick(MyGeometry, InDeltaTime)
    PageBattlePrep.Tick(InDeltaTime)
end

function M:Destruct()
    PageBattlePrep.Destruct()
    S.bBound = false
    Refs = {}
end

return M
