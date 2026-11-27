-- UserWidget/Main/PageHome.lua - 洞府主页控制器(仅显示已落地功能, 未实装系统保持Collapsed)
local UI = require "common.ui"
local Data = require "common.data"

local M = {}

local Refs = {}
local S = {
    AnimAcc = 0,
    HeroFrameIdx = 0,
    PetFrameIdx = 0,
    LastHeroPath = "",
    LastPetPath = "",
    LastPetID = 0,
    LastEnemyID = 0,
}

local HERO_STAT_FORMAT = {
    { label = "攻击", fn = function(h) return UI.Group(h.Attack) end },
    { label = "气血", fn = function(h) return UI.Group(h.MaxHp) end },
    { label = "防御", fn = function(h) return UI.Group(h.Defense) end },
    { label = "速度", fn = function(h) return UI.Group(h.Speed) end },
    { label = "增伤", fn = function(h) return string.format("+%d", h.FinalBonus or 0) end },
    { label = "减伤", fn = function(h) return string.format("+%d", h.FinalReduction or 0) end },
}

-- 保持未做功能隐藏
local function CollapseUnimplemented()
    UI.Show(Refs.RealmPanel, false)
    UI.Show(Refs.QiBurst, false)
    UI.Show(Refs.CultBar, false)
    UI.Show(Refs.OfflineLetter, false)
    UI.Show(Refs.VeinPanel, false)
end

local function RefreshSprites(force)
    local h = Data.Hero
    local hCount = math.max(1, h.IdleFrames or 1)
    local hPath = string.format("%s/%s/%04d.png", h.ArtDir, h.IdleAnim or "idle", S.HeroFrameIdx % hCount)
    if force or hPath ~= S.LastHeroPath then
        S.LastHeroPath = hPath
        UI.SetImagePNG(Refs.ImgHero, hPath, "ui_ico_home")
    end

    local pet = Data.GetSelectedPet()
    if pet then
        local pPath = Data.GetAnimatedFramePath(pet, S.PetFrameIdx)
        if force or pPath ~= S.LastPetPath then
            S.LastPetPath = pPath
            UI.SetImagePNG(Refs.ImgPet, pPath, "ui_ico_home")
        end
    end
end

function M.Refresh()
    Data.EnsureLoaded()
    CollapseUnimplemented()

    local h = Data.Hero
    for i = 1, 6 do
        local def = HERO_STAT_FORMAT[i]
        UI.SetText(Refs.StatTexts[i], string.format("%s  %s", def.label, def.fn(h)))
    end

    local pet = Data.GetSelectedPet()
    if pet then
        if S.LastPetID ~= pet.MonsterID then
            S.LastPetID = pet.MonsterID
            UI.SetAvatarPNG(Refs.ImgSummaryPet, pet.IconImage, "ui_ico_home")
        end
        UI.SetText(Refs.TxtSummaryPetName, string.format("随行灵宠 . %s (#%d)", pet.DisplayName, pet.MonsterID))
        UI.SetText(Refs.TxtSummaryPetDesc, string.format("攻 %s . 防 %s . 血 %s . 速 %s",
            UI.Group(pet.Attack), UI.Group(pet.Defense), UI.Group(pet.MaxHp), UI.Group(pet.Speed)))
    end

    local enemy = Data.GetSelectedEnemy()
    if enemy then
        if S.LastEnemyID ~= enemy.MonsterID then
            S.LastEnemyID = enemy.MonsterID
            UI.SetAvatarPNG(Refs.ImgBossIcon, enemy.IconImage, "ui_ico_battle")
        end
        UI.SetText(Refs.TxtBossName, enemy.DisplayName)
        UI.SetText(Refs.TxtBossSub, string.format("攻 %s . 防 %s . 血 %s . 点击前往演武布阵",
            UI.Group(enemy.Attack), UI.Group(enemy.Defense), UI.Group(enemy.MaxHp)))
    end

    RefreshSprites(true)
end

function M.Bind(host, switchTabFn)
    Refs = {
        RealmPanel = UI.W(host, "Panel_HomeRealmInfo"),
        QiBurst = UI.W(host, "Txt_HomeQiBurst"),
        CultBar = UI.W(host, "Panel_HomeCultivationBar"),
        OfflineLetter = UI.W(host, "Panel_OfflineLetter"),
        VeinPanel = UI.W(host, "Panel_HomeVein"),
        ImgHero = UI.W(host, "Img_HomeHero"),
        ImgPet = UI.W(host, "Img_HomePet"),
        ImgSummaryPet = UI.W(host, "Img_HomeSummaryPetIcon"),
        TxtSummaryPetName = UI.W(host, "Txt_HomeSummaryPetName"),
        TxtSummaryPetDesc = UI.W(host, "Txt_HomeSummaryPetDesc"),
        ImgBossIcon = UI.W(host, "Img_HomeBossIcon"),
        TxtBossName = UI.W(host, "Txt_HomeBossName"),
        TxtBossSub = UI.W(host, "Txt_HomeBossSub"),
        StatTexts = {},
    }
    for i = 0, 5 do
        Refs.StatTexts[i + 1] = UI.W(host, "Txt_HomeStat_" .. i)
    end

    local btnGoBattle = UI.W(host, "Btn_HomeGoBattle")
    if btnGoBattle then
        btnGoBattle.OnClicked:Add(host, function() switchTabFn("battle") end)
    end
    local btnGoLoadout = UI.W(host, "Btn_HomeGoLoadout")
    if btnGoLoadout then
        btnGoLoadout.OnClicked:Add(host, function() switchTabFn("loadout") end)
    end
    local btnGoCodex = UI.W(host, "Btn_HomeGoCodex")
    if btnGoCodex then
        btnGoCodex.OnClicked:Add(host, function() switchTabFn("codex") end)
    end

    S.LastHeroPath = ""
    S.LastPetPath = ""
    S.LastPetID = 0
    S.LastEnemyID = 0
    M.Refresh()
end

function M.Tick(dt)
    S.AnimAcc = S.AnimAcc + dt
    if S.AnimAcc < 0.085 then return end
    S.AnimAcc = 0
    S.HeroFrameIdx = S.HeroFrameIdx + 1
    S.PetFrameIdx = S.PetFrameIdx + 1
    RefreshSprites(false)
end

function M.Destruct()
    Refs = {}
    S.LastHeroPath = ""
    S.LastPetPath = ""
end

return M
