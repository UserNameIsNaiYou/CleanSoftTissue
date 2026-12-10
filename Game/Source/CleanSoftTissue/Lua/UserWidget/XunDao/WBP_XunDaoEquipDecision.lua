--UserWidget/XunDao/WBP_XunDaoEquipDecision.lua - 装备二选一：替换或放弃，落选件碎成灵光
local M = UnLua.Class()
local Shared = require "UserWidget.XunDao.shared"

local S = { bBound = false }

--把新旧装备属性写到左右对比卡
local function ApplyCompare(self)
    local loadout = Shared.Loadout(self)
    if not loadout then
        return
    end
    local newEquip = loadout:GetPendingEquip()
    local oldEquip = loadout:GetPendingOldEquip()

    Shared.SetText(self, "Txt_CompareName_1", tostring(oldEquip.EquipID))
    Shared.SetText(self, "Txt_CompareName_2", tostring(newEquip.EquipID))
    Shared.SetText(self, "Txt_CompareRarity_1", string.format("品质 %d", oldEquip.Rarity))
    Shared.SetText(self, "Txt_CompareRarity_2", string.format("品质 %d", newEquip.Rarity))
end

local function Resolve(self, replaceWithNew)
    local gacha = Shared.Gacha(self)
    if gacha then
        gacha:ResolveEquipDecision(replaceWithNew)
    end
    Shared.HideModal(self, "XunDaoEquipDecision")
end

local function Bind(self)
    if S.bBound then
        return
    end
    S.bBound = true

    Shared.BindModalClose(self, "Btn_CloseDecision", "XunDaoEquipDecision")
    Shared.Bind(self, "Btn_TakeNew", function()
        Resolve(self, true)
    end)
    Shared.Bind(self, "Btn_KeepOld", function()
        Resolve(self, false)
    end)
end

function M:Construct()
    Bind(self)
    ApplyCompare(self)
end

function M:Destruct()
    S.bBound = false
end

return M
