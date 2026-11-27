-- UserWidget/Main/WBP_MainShell.lua - 枯墨留白.千里江山主壳(左侧四主按钮+顶栏+四子页调度)
local M = UnLua.Class()
local UI = require "common.ui"
local PageHome = require "UserWidget.Main.PageHome"
local PageLoadout = require "UserWidget.Main.PageLoadout"
local PageBattlePrep = require "UserWidget.Main.PageBattlePrep"
local PageCodex = require "UserWidget.Main.PageCodex"

local NAV_TABS = {
    {
        key = "home",
        baseY = 148,
        title = "青绿静室",
        seal = "栖\n霞",
        sub = "云锁幽岩开洞府, 一抹栖霞伴仙眠.",
        module = PageHome,
    },
    {
        key = "loadout",
        baseY = 404,
        title = "太清仙箓",
        seal = "鉴\n心",
        sub = "神游内视窥天地, 一念澄明问道心.",
        module = PageLoadout,
    },
    {
        key = "battle",
        baseY = 660,
        title = "寒潭论剑",
        seal = "论\n剑",
        sub = "剑气纵横排云上, 群仙会首笑论剑.",
        module = PageBattlePrep,
    },
    {
        key = "codex",
        baseY = 916,
        title = "千里山海图谱",
        seal = "观\n海",
        sub = "穷极天地录图鉴, 坐看沧溟独观海.",
        module = PageCodex,
    },
}

local S = {
    bBound = false,
    ActiveKey = "home",
}
local Refs = {}

local function SwitchTab(key)
    local matched = nil
    for _, tab in ipairs(NAV_TABS) do
        if tab.key == key then
            matched = tab
            break
        end
    end
    if not matched then return end

    S.ActiveKey = key

    for _, tab in ipairs(NAV_TABS) do
        local isAct = (tab.key == key)
        local nav = Refs.Navs[tab.key]
        if nav then
            if nav.item and nav.item.Slot then
                nav.item.Slot:SetPosition(UE.FVector2D(isAct and 22 or 4, tab.baseY))
            end
            UI.SetUITexture(nav.bg, isAct and "ui_nav_active" or "ui_nav_idle")
            UI.SetTextColor(nav.lbl, isAct and UI.Theme.QingluDeep or UI.Theme.InkMid)
            UI.Show(nav.sealPanel, isAct)
        end
        UI.Show(Refs.Pages[tab.key], isAct)
    end

    UI.SetText(Refs.HdrTitle, matched.title)
    UI.SetText(Refs.HdrChop, (matched.seal:gsub("\n", "")))
    UI.SetText(Refs.HdrSub, matched.sub)

    if matched.module and matched.module.Refresh then
        matched.module.Refresh()
    end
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

    -- 未实装货币资源栏保持Collapsed
    UI.Show(Refs.GlobalRes, false)

    for _, tab in ipairs(NAV_TABS) do
        local k = tab.key
        Refs.Navs[k] = {
            item = UI.W(self, "NavItem_" .. k),
            bg = UI.W(self, "Img_NavBg_" .. k),
            lbl = UI.W(self, "Txt_NavLbl_" .. k),
            sealPanel = UI.W(self, "Panel_NavSeal_" .. k),
            sealTxt = UI.W(self, "Txt_NavSeal_" .. k),
            btn = UI.W(self, "Btn_Nav_" .. k),
        }
        UI.SetText(Refs.Navs[k].sealTxt, tab.seal)
        local btn = Refs.Navs[k].btn
        if btn then
            btn.OnClicked:Add(self, function() SwitchTab(k) end)
        end
    end

    PageHome.Bind(self, SwitchTab)
    PageLoadout.Bind(self, SwitchTab)
    PageBattlePrep.Bind(self)
    PageCodex.Bind(self)
end

function M:Construct()
    Bind(self)
    local startTab = UI.RequestedMainTab or "home"
    UI.RequestedMainTab = nil
    SwitchTab(startTab)
end

function M:Tick(MyGeometry, InDeltaTime)
    for _, tab in ipairs(NAV_TABS) do
        if tab.key == S.ActiveKey and tab.module and tab.module.Tick then
            tab.module.Tick(InDeltaTime)
            break
        end
    end
end

function M:Destruct()
    PageHome.Destruct()
    PageLoadout.Destruct()
    PageBattlePrep.Destruct()
    PageCodex.Destruct()
    S.bBound = false
    Refs = {}
end

return M
