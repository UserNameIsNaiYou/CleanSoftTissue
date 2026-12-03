-- UserWidget/Main/WBP_MainShell.lua - 纯战斗挑战主壳(锁定展示PageBattlePrep并隐藏非战斗页签)
local M = UnLua.Class()
local UI = require "common.ui"
local PageBattlePrep = require "UserWidget.Main.PageBattlePrep"

local BATTLE_TAB = {
    key = "battle",
    baseY = 660,
    title = "寒潭论剑",
    seal = "论\n剑",
    sub = "灵宠, 招式与秘术自由配装, 即刻挥墨入阵演武.",
}

local S = {
    bBound = false,
}
local Refs = {}

local function ActivateBattlePrep()
    for _, key in ipairs({ "home", "loadout", "codex" }) do
        local nav = Refs.Navs[key]
        if nav then
            UI.Show(nav.item, false)
        end
        UI.Show(Refs.Pages[key], false)
    end

    local battleNav = Refs.Navs.battle
    if battleNav then
        UI.Show(battleNav.item, true)
        if battleNav.item and battleNav.item.Slot then
            battleNav.item.Slot:SetPosition(UE.FVector2D(22, BATTLE_TAB.baseY))
        end
        UI.SetUITexture(battleNav.bg, "ui_nav_active")
        UI.SetTextColor(battleNav.lbl, UI.Theme.QingluDeep)
        UI.Show(battleNav.sealPanel, true)
        UI.SetText(battleNav.sealTxt, BATTLE_TAB.seal)
    end

    UI.Show(Refs.Pages.battle, true)
    UI.SetText(Refs.HdrTitle, BATTLE_TAB.title)
    UI.SetText(Refs.HdrChop, "论剑")
    UI.SetText(Refs.HdrSub, BATTLE_TAB.sub)

    PageBattlePrep.Refresh()
end

local function Bind(self)
    if S.bBound then return end
    S.bBound = true

    Refs = {
        HdrTitle = UI.W(self, "Txt_HdrTitle"),
        HdrChop = UI.W(self, "Txt_HdrChop"),
        HdrSub = UI.W(self, "Txt_HdrSub"),
        GlobalRes = UI.W(self, "Panel_GlobalRes"),
        Pages = {
            home = UI.W(self, "Page_Home"),
            loadout = UI.W(self, "Page_Loadout"),
            battle = UI.W(self, "Page_BattlePrep"),
            codex = UI.W(self, "Page_Codex"),
        },
        Navs = {},
    }

    UI.Show(Refs.GlobalRes, false)

    for _, k in ipairs({ "home", "loadout", "battle", "codex" }) do
        Refs.Navs[k] = {
            item = UI.W(self, "NavItem_" .. k),
            bg = UI.W(self, "Img_NavBg_" .. k),
            lbl = UI.W(self, "Txt_NavLbl_" .. k),
            sealPanel = UI.W(self, "Panel_NavSeal_" .. k),
            sealTxt = UI.W(self, "Txt_NavSeal_" .. k),
            btn = UI.W(self, "Btn_Nav_" .. k),
        }
    end

    if Refs.Navs.battle and Refs.Navs.battle.btn then
        Refs.Navs.battle.btn.OnClicked:Add(self, function() ActivateBattlePrep() end)
    end

    PageBattlePrep.Bind(self)
end

function M:Construct()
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
