--UserWidget/XunDao/WBP_XunDaoArt.lua - 秘术页：三个秘法槽与已拥有列表
local M = UnLua.Class()
local Shared = require "UserWidget.XunDao.shared"

local S = { bBound = false }

--秘法池条目，行键取自DT_GachaPool的Pool.SecretArt
local ArtRows = {
    { Button = "Btn_ArtRow_1", State = "Txt_ArtState_1", Name = "Txt_ArtName_1", ID = "Battle.Occultism.121001" },
    { Button = "Btn_ArtRow_2", State = "Txt_ArtState_2", Name = "Txt_ArtName_2", ID = "Battle.Occultism.121002" },
    { Button = "Btn_ArtRow_3", State = "Txt_ArtState_3", Name = "Txt_ArtName_3", ID = "Battle.Occultism.121004" },
    { Button = "Btn_ArtRow_4", State = "Txt_ArtState_4", Name = "Txt_ArtName_4", ID = "Battle.Occultism.122001" },
    { Button = "Btn_ArtRow_5", State = "Txt_ArtState_5", Name = "Txt_ArtName_5", ID = "Battle.Occultism.123002" },
}

local function Refresh(self)
    local loadout = Shared.Loadout(self)
    if not loadout then
        return
    end
    local gameData = Shared.GameData(self)
    local slots = loadout:GetSecretArts()

    for index = 1, 3 do
        local slot = Shared.ArrayGet(slots, index)
        local titleWidget = string.format("Txt_ArtSlotTitle_%d", index)
        if slot and slot.SecretArtID ~= "" then
            local title = tostring(slot.SecretArtID)
            if gameData then
                local row = gameData:FindSecretArt(slot.SecretArtID)
                if row and row.DisplayName ~= "" then
                    title = row.DisplayName
                end
            end
            Shared.SetText(self, titleWidget, title)
            Shared.SetText(self, string.format("Txt_ArtSlotTrigger_%d", index), string.format("星级 %d", slot.Star))
        else
            Shared.SetText(self, titleWidget, "空槽")
            Shared.SetText(self, string.format("Txt_ArtSlotTrigger_%d", index), "未装配")
        end
    end

    for _, entry in ipairs(ArtRows) do
        if gameData then
            local row = gameData:FindSecretArt(entry.ID)
            if row and row.DisplayName ~= "" then
                Shared.SetText(self, entry.Name, row.DisplayName)
            end
        end
        if loadout:IsSecretArtUnlocked(entry.ID) then
            Shared.SetText(self, entry.State, "已解锁")
        else
            Shared.SetText(self, entry.State, "未解锁")
        end
    end
end

local function Bind(self)
    if S.bBound then
        return
    end
    S.bBound = true

    --点行装配到第一个空槽，全满时装配到 1 号槽
    for _, entry in ipairs(ArtRows) do
        Shared.Bind(self, entry.Button, function()
            local loadout = Shared.Loadout(self)
            if not loadout then
                return
            end
            local slots = loadout:GetSecretArts()
            local targetSlot = 1
            for index = 1, 3 do
                local slot = Shared.ArrayGet(slots, index)
                if not slot or slot.SecretArtID == "" then
                    targetSlot = index
                    break
                end
            end
            if loadout:EquipSecretArt(targetSlot, entry.ID) then
                Refresh(self)
            end
        end)
    end

    for index = 1, 3 do
        Shared.Bind(self, string.format("Btn_ArtSlot_%d", index), function()
            local loadout = Shared.Loadout(self)
            if loadout then
                loadout:EquipSecretArt(index, "")
                Refresh(self)
            end
        end)
    end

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
