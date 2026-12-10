--UserWidget/XunDao/WBP_XunDaoSkill.lua - 招式页：当前招式与招式池五行的免费切换
local M = UnLua.Class()
local Shared = require "UserWidget.XunDao.shared"

local S = { bBound = false }

--招式池五行，行键取自DT_GachaPool的Pool.Skill条目
local SkillRows = {
    { Button = "Btn_SkillRow_1", State = "Txt_SkillState_1", Name = "Txt_SkillName_1", ID = "Battle.Trick.Active.ZhanXian" },
    { Button = "Btn_SkillRow_2", State = "Txt_SkillState_2", Name = "Txt_SkillName_2", ID = "Battle.Trick.Active.QingLian" },
    { Button = "Btn_SkillRow_3", State = "Txt_SkillState_3", Name = "Txt_SkillName_3", ID = "Battle.Trick.Active.ShenLei" },
    { Button = "Btn_SkillRow_4", State = "Txt_SkillState_4", Name = "Txt_SkillName_4", ID = "Battle.Trick.Active.LiHuo" },
    { Button = "Btn_SkillRow_5", State = "Txt_SkillState_5", Name = "Txt_SkillName_5", ID = "Battle.Trick.Active.JingShi" },
}

local function Refresh(self)
    local loadout = Shared.Loadout(self)
    if not loadout then
        return
    end
    local gameData = Shared.GameData(self)
    local equipped = loadout:GetEquippedSkillID()
    local star = loadout:GetSkillStar(equipped)

    local title = "未装配招式"
    if equipped ~= "" and gameData then
        local row = gameData:FindSkill(tostring(equipped))
        if row and row.DisplayName ~= "" then
            title = row.DisplayName
        else
            title = tostring(equipped)
        end
    end
    Shared.SetText(self, "Txt_EquippedTitle", title)
    Shared.SetText(self, "Txt_EquippedMeta", string.format("当前星级 %d · 改动下一场生效", star))

    for _, entry in ipairs(SkillRows) do
        if gameData then
            local row = gameData:FindSkill(entry.ID)
            if row and row.DisplayName ~= "" then
                Shared.SetText(self, entry.Name, row.DisplayName)
            end
        end
        local unlocked = loadout:IsSkillUnlocked(entry.ID)
        if tostring(equipped) == entry.ID then
            Shared.SetText(self, entry.State, "已装备")
        elseif unlocked then
            Shared.SetText(self, entry.State, "切换")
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

    for _, entry in ipairs(SkillRows) do
        Shared.Bind(self, entry.Button, function()
            local loadout = Shared.Loadout(self)
            if loadout and loadout:EquipSkill(entry.ID) then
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
