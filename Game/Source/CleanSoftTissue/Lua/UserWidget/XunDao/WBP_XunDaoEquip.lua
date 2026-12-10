--UserWidget/XunDao/WBP_XunDaoEquip.lua - 装备页：12 部位与属性汇总
local M = UnLua.Class()
local Shared = require "UserWidget.XunDao.shared"

local S = { bBound = false }

--属性汇总展示顺序，与EXunDaoStat一致
local StatCells = {
    { Widget = "Txt_StatValue_01", Key = "Attack",          Label = "攻击" },
    { Widget = "Txt_StatValue_02", Key = "MaxHP",           Label = "生命" },
    { Widget = "Txt_StatValue_03", Key = "Defense",         Label = "防御" },
    { Widget = "Txt_StatValue_04", Key = "CritRate",        Label = "暴击" },
    { Widget = "Txt_StatValue_05", Key = "CritDamage",      Label = "暴伤" },
    { Widget = "Txt_StatValue_06", Key = "Speed",           Label = "速度" },
    { Widget = "Txt_StatValue_07", Key = "EnergyRegen",     Label = "充能" },
    { Widget = "Txt_StatValue_08", Key = "DamageReduction", Label = "减伤" },
    { Widget = "Txt_StatValue_09", Key = "LifeSteal",       Label = "吸血" },
    { Widget = "Txt_StatValue_10", Key = "HPRegen",         Label = "回血" },
}

local function Refresh(self)
    local loadout = Shared.Loadout(self)
    if not loadout then
        return
    end

    local equipment = loadout:GetEquipment()
    for index = 1, 12 do
        local equip = Shared.ArrayGet(equipment, index)
        local nameWidget = string.format("Txt_SlotName_%02d", index)
        local statWidget = string.format("Txt_SlotStat_%02d", index)
        if equip and equip.EquipID ~= "" then
            Shared.SetText(self, nameWidget, tostring(equip.EquipID))
            Shared.SetText(self, statWidget, string.format("等级 %d", equip.ItemLevel))
        else
            Shared.SetText(self, nameWidget, string.format("部位 %02d", index))
            Shared.SetText(self, statWidget, "空位")
        end
    end

    local stats = loadout:GetEquipmentStats()
    for _, cell in ipairs(StatCells) do
        local value = stats[cell.Key] or 0
        if math.abs(value) < 0.001 then
            Shared.SetText(self, cell.Widget, "+0")
        else
            Shared.SetText(self, cell.Widget, string.format("+%d", math.floor(value)))
        end
    end
end

local function Bind(self)
    if S.bBound then
        return
    end
    S.bBound = true
    for _, entry in ipairs({
        { Button = "Btn_NavHud",   Page = "XunDaoHud" },
        { Button = "Btn_NavGacha", Page = "XunDaoGacha" },
        { Button = "Btn_NavEquip", Page = "XunDaoEquip" },
        { Button = "Btn_NavSkill", Page = "XunDaoSkill" },
        { Button = "Btn_NavArt",   Page = "XunDaoArt" },
        { Button = "Btn_NavPet",   Page = "XunDaoPet" },
    }) do
        Shared.Bind(self, entry.Button, function()
            Shared.ShowPage(self, entry.Page)
        end)
    end
end

function M:Construct()
    Bind(self)
    Refresh(self)
end

function M:Destruct()
    S.bBound = false
end

return M
