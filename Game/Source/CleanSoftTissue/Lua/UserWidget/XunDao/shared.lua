--UserWidget/XunDao/shared.lua - 寻道挂机界面共享工具：子系统取用、页面切换与按钮绑定
local M = {}

local UI = require "common.ui"

--六个导航页在UIList中的键
M.PageKeys = {
    "XunDaoHud",
    "XunDaoGacha",
    "XunDaoEquip",
    "XunDaoSkill",
    "XunDaoArt",
    "XunDaoPet",
}

--四个弹窗在UIList中的键
M.ModalKeys = {
    "XunDaoMonsterDetail",
    "XunDaoBattleReport",
    "XunDaoEquipDecision",
    "XunDaoMail",
}

--按子系统类取实例，缺失时返回nil而不是抛错
function M.Economy(host)
    return UE.UXunDaoEconomySubsystem.Get(host)
end

function M.Loadout(host)
    return UE.UXunDaoLoadoutSubsystem.Get(host)
end

function M.Gacha(host)
    return UE.UXunDaoGachaSubsystem.Get(host)
end

function M.GameData(host)
    return UE.UXunDaoGameDataSubsystem.Get(host)
end

--千分位，用于灵光等大数值展示
function M.Grouped(value)
    local text = string.format("%d", math.floor(value or 0))
    local chars = {}
    local count = 0
    for i = #text, 1, -1 do
        local ch = string.sub(text, i, i)
        table.insert(chars, 1, ch)
        count = count + 1
        if count % 3 == 0 and i > 1 then
            table.insert(chars, 1, ",")
        end
    end
    return table.concat(chars)
end

--统一数组取值，兼容UnLua的TArray包装与Lua原生表
function M.ArrayGet(array, index)
    if not array then
        return nil
    end
    if array.Get then
        return array:Get(index)
    end
    return array[index]
end

--安全写文本
function M.SetText(host, widgetName, text)
    local widget = UI.W(host, widgetName)
    if widget then
        widget:SetText(text)
        return true
    end
    return false
end

--安全绑按钮，重复绑定时先解绑
function M.Bind(host, widgetName, handler)
    local widget = UI.W(host, widgetName)
    if not widget then
        return false
    end
    widget.OnClicked:Remove(host, handler)
    widget.OnClicked:Add(host, handler)
    return true
end

--把HUD顶部数据带与侧栏按当前经济态刷新
function M.RefreshEconomy(host)
    local economy = M.Economy(host)
    if not economy then
        return
    end
    local currentFloor = economy:GetCurrentFloor()
    local maxCleared = economy:GetMaxClearedFloor()
    local spirit = economy:GetSpiritLight()
    local perSecond = economy:GetOnlineSpiritPerSecond()

    M.SetText(host, "Txt_BandValue_1", string.format("%02d", currentFloor))
    M.SetText(host, "Txt_BandValue_2", string.format("%02d", maxCleared))
    M.SetText(host, "Txt_BandValue_3", M.Grouped(spirit))
    M.SetText(host, "Txt_BandValue_4", string.format("+%d / 秒", math.floor(perSecond)))

    M.SetText(host, "Txt_HeadLeft", string.format("寻道挂机 · 第 %02d 层", currentFloor))
    M.SetText(host, "Txt_SideFloor", string.format("%02d", currentFloor))
    M.SetText(host, "Txt_SideValue_1", string.format("%02d", maxCleared))
    M.SetText(host, "Txt_SideValue_2", M.Grouped(spirit))
    M.SetText(host, "Txt_SideValue_3", string.format("+%d", math.floor(perSecond)))
    M.SetText(host, "Txt_FootRight", string.format("P.%02d", currentFloor))
end

--按UIList键显示一张页面，其余导航页折叠
function M.ShowPage(host, pageKey)
    local uiSubsystem = UE.UCleanSoftTissueUISubsystem.Get(host)
    if not uiSubsystem then
        return false
    end
    for _, key in ipairs(M.PageKeys) do
        if key == pageKey then
            uiSubsystem:ShowUI(key)
        else
            uiSubsystem:HideUI(key)
        end
    end
    return true
end

--显示一个弹窗
function M.ShowModal(host, modalKey)
    local uiSubsystem = UE.UCleanSoftTissueUISubsystem.Get(host)
    if not uiSubsystem then
        return false
    end
    uiSubsystem:ShowUI(modalKey)
    return true
end

--折叠一个弹窗
function M.HideModal(host, modalKey)
    local uiSubsystem = UE.UCleanSoftTissueUISubsystem.Get(host)
    if not uiSubsystem then
        return false
    end
    uiSubsystem:HideUI(modalKey)
    return true
end

--弹窗统一绑定关闭按钮
function M.BindModalClose(host, buttonName, modalKey)
    M.Bind(host, buttonName, function()
        M.HideModal(host, modalKey)
    end)
    M.Bind(host, "Btn_ScrimClose", function()
        M.HideModal(host, modalKey)
    end)
end

return M
