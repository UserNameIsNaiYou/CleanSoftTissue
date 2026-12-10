--UserWidget/XunDao/WBP_XunDaoPet.lua - 灵宠页：出战唯一一只与主角前后站位
local M = UnLua.Class()
local Shared = require "UserWidget.XunDao.shared"

local S = { bBound = false }

--灵宠池条目，行键取自DT_GachaPool的Pool.Pet与DT_Pet
local PetRows = {
    { Button = "Btn_PetRow_1", State = "Txt_PetState_1", Name = "Txt_PetName_1", ID = "Battle.Pet.111001" },
    { Button = "Btn_PetRow_2", State = "Txt_PetState_2", Name = "Txt_PetName_2", ID = "Battle.Pet.111003" },
    { Button = "Btn_PetRow_3", State = "Txt_PetState_3", Name = "Txt_PetName_3", ID = "Battle.Pet.112002" },
}

local function Refresh(self)
    local loadout = Shared.Loadout(self)
    if not loadout then
        return
    end
    local equipped = tostring(loadout:GetEquippedPetID())
    local position = loadout:GetPetPosition()

    if equipped ~= "" then
        Shared.SetText(self, "Txt_PetTitle", equipped)
    else
        Shared.SetText(self, "Txt_PetTitle", "未出战灵宠")
    end
    Shared.SetText(self, "Txt_PetPosHead", string.format("站位 · %d", position))

    for _, entry in ipairs(PetRows) do
        if equipped == entry.ID then
            Shared.SetText(self, entry.State, "已上阵")
        elseif loadout:IsPetUnlocked(entry.ID) then
            Shared.SetText(self, entry.State, "上阵")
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

    for _, entry in ipairs(PetRows) do
        Shared.Bind(self, entry.Button, function()
            local loadout = Shared.Loadout(self)
            if loadout and loadout:SetPetDeployment(entry.ID, UE.EXunDaoPetPosition.BehindHero) then
                Refresh(self)
            end
        end)
    end

    Shared.Bind(self, "Btn_PetInFront", function()
        local loadout = Shared.Loadout(self)
        local equipped = loadout and loadout:GetEquippedPetID()
        if loadout and equipped and tostring(equipped) ~= "" then
            loadout:SetPetDeployment(equipped, UE.EXunDaoPetPosition.InFrontOfHero)
            Refresh(self)
        end
    end)

    Shared.Bind(self, "Btn_PetBehind", function()
        local loadout = Shared.Loadout(self)
        local equipped = loadout and loadout:GetEquippedPetID()
        if loadout and equipped and tostring(equipped) ~= "" then
            loadout:SetPetDeployment(equipped, UE.EXunDaoPetPosition.BehindHero)
            Refresh(self)
        end
    end)

    Shared.Bind(self, "Btn_PetUnequip", function()
        local loadout = Shared.Loadout(self)
        if loadout then
            loadout:SetPetDeployment("", UE.EXunDaoPetPosition.NotDeployed)
            Refresh(self)
        end
    end)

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
