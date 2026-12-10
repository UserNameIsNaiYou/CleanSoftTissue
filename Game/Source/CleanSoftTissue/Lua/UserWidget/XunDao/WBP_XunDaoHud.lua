--UserWidget/XunDao/WBP_XunDaoHud.lua - 挂机页：数据带刷新与六页导航入口
local M = UnLua.Class()
local UI = require "common.ui"
local Shared = require "UserWidget.XunDao.shared"

local S = {
    bBound = false,
    ElapsedSinceRefresh = 0.0,
    RefreshInterval = 0.25,
}

--导航键到UIList页面键
local NavTargets = {
    { Button = "Btn_NavHud",   Page = "XunDaoHud" },
    { Button = "Btn_NavGacha", Page = "XunDaoGacha" },
    { Button = "Btn_NavEquip", Page = "XunDaoEquip" },
    { Button = "Btn_NavSkill", Page = "XunDaoSkill" },
    { Button = "Btn_NavArt",   Page = "XunDaoArt" },
    { Button = "Btn_NavPet",   Page = "XunDaoPet" },
}

--功能入口键到UIList页面键
local EntryTargets = {
    { Button = "Btn_EntryGacha", Page = "XunDaoGacha" },
    { Button = "Btn_EntryEquip", Page = "XunDaoEquip" },
    { Button = "Btn_EntrySkill", Page = "XunDaoSkill" },
    { Button = "Btn_EntryArt",   Page = "XunDaoArt" },
    { Button = "Btn_EntryPet",   Page = "XunDaoPet" },
}

local function OpenPage(host, pageKey)
    Shared.RefreshEconomy(host)
    Shared.ShowPage(host, pageKey)
end

local function Bind(self)
    if S.bBound then
        return
    end
    S.bBound = true

    for _, entry in ipairs(NavTargets) do
        Shared.Bind(self, entry.Button, function()
            OpenPage(self, entry.Page)
        end)
    end
    for _, entry in ipairs(EntryTargets) do
        Shared.Bind(self, entry.Button, function()
            OpenPage(self, entry.Page)
        end)
    end
end

function M:Construct()
    UI.EnableWidgetTick(self)
    Bind(self)
    Shared.RefreshEconomy(self)
end

function M:Tick(MyGeometry, InDeltaTime)
    S.ElapsedSinceRefresh = S.ElapsedSinceRefresh + InDeltaTime
    if S.ElapsedSinceRefresh < S.RefreshInterval then
        return
    end
    S.ElapsedSinceRefresh = 0.0
    Shared.RefreshEconomy(self)
end

function M:Destruct()
    S.bBound = false
    S.ElapsedSinceRefresh = 0.0
end

return M
