-- UserWidget/Main/PageLoadout.lua - 仙途总览页(道体真实属性+基础招式/DT_Skill+当前灵宠, 未做装备槽隐藏)
local UI = require "common.ui"
local Data = require "common.data"

local M = {}

local Refs = {}
local S = {
    AnimAcc = 0,
    HeroFrameIdx = 0,
    LastHeroPath = "",
    SelectedInspect = "skill_base",
    SkillItems = {},
}

local function CollapseUnimplemented()
    UI.Show(Refs.HeroSub, false)
    UI.Show(Refs.EqLeft, false)
    UI.Show(Refs.EqRight, false)
    UI.Show(Refs.ExtraStats, false)
    UI.Show(Refs.PetCard1, false)
end

--详情条图标: 灵宠头像裁圆, 其余图标恢复普通绘制
local function SetInspectInfo(iconDisk, title, stat, desc, bRoundAvatar)
    if bRoundAvatar then
        UI.SetAvatarPNG(Refs.InspIcon, iconDisk, "ui_ico_loadout")
    else
        UI.SetRoundClipping(Refs.InspIcon, false)
        UI.SetImagePNG(Refs.InspIcon, iconDisk, "ui_ico_loadout")
    end
    UI.SetText(Refs.InspTitle, title)
    UI.SetText(Refs.InspStat, stat)
    UI.SetText(Refs.InspDesc, desc)
end

local function RefreshHeroSprite(force)
    local h = Data.Hero
    local count = math.max(1, h.IdleFrames or 1)
    local path = string.format("%s/%s/%04d.png", h.ArtDir, h.IdleAnim or "idle", S.HeroFrameIdx % count)
    if force or path ~= S.LastHeroPath then
        S.LastHeroPath = path
        UI.SetImagePNG(Refs.ImgHero, path, "ui_ico_loadout")
    end
end

function M.Refresh()
    Data.EnsureLoaded()
    CollapseUnimplemented()

    local h = Data.Hero
    UI.SetText(Refs.HeroName, h.Name)

    local statLines = {
        string.format("攻击  %s", UI.Group(h.Attack)),
        string.format("气血  %s", UI.Group(h.MaxHp)),
        string.format("防御  %s", UI.Group(h.Defense)),
        string.format("速度  %s", UI.Group(h.Speed)),
        string.format("最终增伤  +%d", h.FinalBonus or 0),
        string.format("最终减伤  +%d", h.FinalReduction or 0),
    }
    for i = 1, 6 do
        UI.SetText(Refs.StatTexts[i], statLines[i])
    end

    -- 构造真实技能条目: 战斗普攻GA + DT_Skill前两条
    S.SkillItems = {
        {
            icon = h.Portrait,
            name = "基础剑击 (GAS 普攻)",
            meta = "倍率 100% . 行动序轴路程 10,000",
            desc = "C++ CleanSoftTissueBattleAttackGA 实时执行并计算攻防减伤后直接施加DamageGE.",
        }
    }
    for idx, sk in ipairs(Data.Skills) do
        if idx <= 2 then
            table.insert(S.SkillItems, {
                icon = sk.IconPath,
                name = string.format("%s (DT_Skill #%d)", sk.DisplayName, sk.SkillID),
                meta = string.format("%s . 冷却 %.1fs . 耗能 %d . 威力 %d",
                    sk.SkillType == "active" and "主动" or "被动", sk.CD or 0, sk.EnergyCost or 0, sk.Damage or 0),
                desc = string.format("源自 /Game/Data/DT_Skill 配置表行 %s.", sk.RowName),
            })
        end
    end

    for i = 1, 3 do
        local slot = Refs.SkillSlots[i]
        local item = S.SkillItems[i]
        if slot then
            UI.Show(slot.panel, item ~= nil)
            if item then
                UI.SetImagePNG(slot.icon, item.icon, "ui_ico_loadout")
                UI.SetText(slot.name, item.name)
                UI.SetText(slot.meta, item.meta)
            end
        end
    end

    local pet = Data.GetSelectedPet()
    if pet then
        UI.Show(Refs.PetCard0, true)
        UI.SetAvatarPNG(Refs.PetIcon0, pet.IconImage, "ui_ico_home")
        UI.SetText(Refs.PetName0, string.format("%s (#%d)", pet.DisplayName, pet.MonsterID))
        UI.SetText(Refs.PetMeta0, string.format("攻 %s . 防 %s . 血 %s . 速 %s",
            UI.Group(pet.Attack), UI.Group(pet.Defense), UI.Group(pet.MaxHp), UI.Group(pet.Speed)))
    else
        UI.Show(Refs.PetCard0, false)
    end

    if S.SelectedInspect == "pet" and pet then
        SetInspectInfo(pet.IconImage, pet.DisplayName,
            string.format("随行灵宠 . 攻 %s . 防 %s . 血 %s . 速 %s",
                UI.Group(pet.Attack), UI.Group(pet.Defense), UI.Group(pet.MaxHp), UI.Group(pet.Speed)),
            "已在演武出战位选用该灵宠(PetTag同步传入FStartBattleData).", true)
    else
        local first = S.SkillItems[1]
        if first then
            SetInspectInfo(first.icon, first.name, first.meta, first.desc)
        end
    end

    RefreshHeroSprite(true)
end

function M.Bind(host, switchTabFn)
    Refs = {
        ImgHero = UI.W(host, "Img_LoadoutHero"),
        HeroName = UI.W(host, "Txt_LoadoutHeroName"),
        HeroSub = UI.W(host, "Txt_LoadoutHeroSub"),
        EqLeft = UI.W(host, "Panel_LoadoutEqLeft"),
        EqRight = UI.W(host, "Panel_LoadoutEqRight"),
        ExtraStats = UI.W(host, "Panel_LoadoutStatExtra"),
        PetCard0 = UI.W(host, "Panel_LoadoutPet_0"),
        PetCard1 = UI.W(host, "Panel_LoadoutPet_1"),
        PetIcon0 = UI.W(host, "Img_LoadoutPet_0"),
        PetName0 = UI.W(host, "Txt_LoadoutPetName_0"),
        PetMeta0 = UI.W(host, "Txt_LoadoutPetMeta_0"),
        InspIcon = UI.W(host, "Img_LoadoutInspIcon"),
        InspTitle = UI.W(host, "Txt_LoadoutInspTitle"),
        InspStat = UI.W(host, "Txt_LoadoutInspStat"),
        InspDesc = UI.W(host, "Txt_LoadoutInspDesc"),
        StatTexts = {},
        SkillSlots = {},
    }

    for i = 0, 5 do
        Refs.StatTexts[i + 1] = UI.W(host, "Txt_LoadoutStat_" .. i)
    end
    for i = 0, 2 do
        local idx = i + 1
        Refs.SkillSlots[idx] = {
            panel = UI.W(host, "Panel_LoadoutSkill_" .. i),
            icon = UI.W(host, "Img_LoadoutSkill_" .. i),
            name = UI.W(host, "Txt_LoadoutSkillName_" .. i),
            meta = UI.W(host, "Txt_LoadoutSkillMeta_" .. i),
            btn = UI.W(host, "Btn_LoadoutSkill_" .. i),
        }
        local btn = Refs.SkillSlots[idx].btn
        if btn then
            btn.OnClicked:Add(host, function()
                S.SelectedInspect = "skill_" .. idx
                local item = S.SkillItems[idx]
                if item then
                    SetInspectInfo(item.icon, item.name, item.meta, item.desc)
                end
            end)
        end
    end

    local btnPet0 = UI.W(host, "Btn_LoadoutPet_0")
    if btnPet0 then
        btnPet0.OnClicked:Add(host, function()
            S.SelectedInspect = "pet"
            local pet = Data.GetSelectedPet()
            if pet then
                SetInspectInfo(pet.IconImage, pet.DisplayName,
                    string.format("随行灵宠 . 攻 %s . 防 %s . 血 %s . 速 %s",
                        UI.Group(pet.Attack), UI.Group(pet.Defense), UI.Group(pet.MaxHp), UI.Group(pet.Speed)),
                    "前往演武页面可更换出战灵宠与对手.", true)
            end
        end)
    end

    local btnToBattle = UI.W(host, "Btn_LoadoutToBattle")
    if btnToBattle then
        btnToBattle.OnClicked:Add(host, function() switchTabFn("battle") end)
    end

    S.LastHeroPath = ""
    M.Refresh()
end

function M.Tick(dt)
    S.AnimAcc = S.AnimAcc + dt
    if S.AnimAcc < 0.085 then return end
    S.AnimAcc = 0
    S.HeroFrameIdx = S.HeroFrameIdx + 1
    RefreshHeroSprite(false)
end

function M.Destruct()
    Refs = {}
    S.LastHeroPath = ""
end

return M
