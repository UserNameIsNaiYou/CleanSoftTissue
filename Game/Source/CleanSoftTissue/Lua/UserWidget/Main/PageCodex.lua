-- UserWidget/Main/PageCodex.lua - 千里山海图谱(直读DT_Monster与DT_Skill真实图标及属性, 未做解锁系统隐藏)
local UI = require "common.ui"
local Data = require "common.data"

local M = {}

local CODEX_POOL_CAPACITY = 88
local Refs = {}
local S = {
    ActiveTab = "pets", -- "pets" | "occultisms" | "skills"
    SelectedIndex = 1,
    FullArtMode = false,
    CurrentItems = {},
    AnimAcc = 0,
    FrameIdx = 0,
    LastShowcasePath = "",
}

local function CollapseUnimplemented()
    UI.Show(Refs.ProgressPanel, false)
    UI.Show(Refs.BonusText, false)
end

local function ApplyFullArtState()
    local bFull = S.FullArtMode
    UI.Show(Refs.InfoPanel, not bFull)
    UI.SetText(Refs.TxtFullArtBtn, bFull and "收回画卷" or "清赏全身")
    if Refs.ShowcaseArt then
        if bFull then
            Refs.ShowcaseArt:SetRenderScale(UE.FVector2D(1.32, 1.32))
            Refs.ShowcaseArt:SetRenderTranslation(UE.FVector2D(0, 140))
        else
            Refs.ShowcaseArt:SetRenderScale(UE.FVector2D(1.0, 1.0))
            Refs.ShowcaseArt:SetRenderTranslation(UE.FVector2D(0, 0))
        end
    end
end

local function RefreshShowcase(forceArt)
    local item = S.CurrentItems[S.SelectedIndex]
    if not item then return end

    if S.ActiveTab == "skills" then
        if forceArt then
            UI.SetImagePNG(Refs.ShowcaseArt, item.IconPath, "ui_ico_codex")
        end
        UI.SetText(Refs.Title, item.DisplayName)
        UI.SetText(Refs.Tag, string.format("DT_Skill #%d", item.SkillID))
        UI.SetText(Refs.Lore, string.format("数据表行: %s   类型: %s", item.RowName, tostring(item.Category)))
        UI.SetText(Refs.SkillTitle, "技能数值")
        UI.SetText(Refs.SkillDesc, string.format("触发时机 %s . 冷却 %d 回合 . 能量消耗 %d",
            tostring(item.TriggerTiming), item.CooldownRounds or 0, item.EnergyCost or 0))
    else
        local framePath = Data.GetAnimatedFramePath(item, S.FrameIdx)
        if forceArt or framePath ~= S.LastShowcasePath then
            S.LastShowcasePath = framePath
            UI.SetImagePNG(Refs.ShowcaseArt, framePath, "ui_ico_codex")
        end
        UI.SetText(Refs.Title, item.DisplayName)
        UI.SetText(Refs.Tag, string.format("%s #%d", item.Category, item.MonsterID))
        UI.SetText(Refs.Lore, string.format("表行名: %s . 动画帧数(站立:%d / 攻击:%d)",
            item.RowName, item.FrameCount or 0, item.AttackFrames or 0))
        UI.SetText(Refs.SkillTitle, "DT_Monster 配置属性")
        UI.SetText(Refs.SkillDesc, string.format(
            "攻击 %s . 防御 %s . 生命 %s . 速度 %s\n暴击 %d . 连击 %d . 闪避 %d . 击晕 %d",
            UI.Group(item.Attack), UI.Group(item.Defense), UI.Group(item.MaxHp), UI.Group(item.Speed),
            item.Crit or 0, item.Combo or 0, item.Dodge or 0, item.Stun or 0))
    end
end

local function RefreshGrid()
    UI.SetButtonActive(Refs.TabPets, Refs.TxtTabPets, S.ActiveTab == "pets")
    UI.SetButtonActive(Refs.TabOcc, Refs.TxtTabOcc, S.ActiveTab == "occultisms")
    UI.SetButtonActive(Refs.TabSkills, Refs.TxtTabSkills, S.ActiveTab == "skills")

    if S.ActiveTab == "pets" then
        S.CurrentItems = Data.Pets
    elseif S.ActiveTab == "occultisms" then
        S.CurrentItems = Data.Occultisms
    else
        S.CurrentItems = Data.Skills
    end

    if S.SelectedIndex > #S.CurrentItems then
        S.SelectedIndex = 1
    end
    UI.SetText(Refs.CountHint, string.format("共收录 %d 条真实配置", #S.CurrentItems))

    for i = 1, CODEX_POOL_CAPACITY do
        local card = Refs.Cards[i]
        local item = S.CurrentItems[i]
        if card then
            UI.Show(card.box, item ~= nil)
            if item then
                local bSel = (i == S.SelectedIndex)
                UI.SetUITexture(card.bg, bSel and "ui_scroll_panel_qinglu" or "ui_scroll_panel_light")
                UI.Show(card.lock, false)
                if S.ActiveTab == "skills" then
                    UI.SetImagePNG(card.art, item.IconPath, "ui_ico_codex")
                    UI.SetText(card.tag, tostring(item.Category))
                    UI.SetText(card.name, item.DisplayName)
                else
                    UI.SetImagePNG(card.art, item.IconImage, "ui_ico_codex")
                    UI.SetText(card.tag, "#" .. tostring(item.MonsterID))
                    UI.SetText(card.name, item.DisplayName)
                end
            end
        end
    end

    RefreshShowcase(true)
end

local function SwitchTab(tabName)
    S.ActiveTab = tabName
    S.SelectedIndex = 1
    S.LastShowcasePath = ""
    RefreshGrid()
end

function M.Refresh()
    Data.EnsureLoaded()
    CollapseUnimplemented()
    ApplyFullArtState()
    RefreshGrid()
end

function M.Bind(host)
    Refs = {
        ProgressPanel = UI.W(host, "Panel_CodexProgress"),
        BonusText = UI.W(host, "Txt_CodexBonus"),
        TabPets = UI.W(host, "Btn_CodexTab_pets"),
        TxtTabPets = UI.W(host, "Txt_Btn_CodexTab_pets"),
        TabOcc = UI.W(host, "Btn_CodexTab_occultisms"),
        TxtTabOcc = UI.W(host, "Txt_Btn_CodexTab_occultisms"),
        TabSkills = UI.W(host, "Btn_CodexTab_skills"),
        TxtTabSkills = UI.W(host, "Txt_Btn_CodexTab_skills"),
        CountHint = UI.W(host, "Txt_CodexCountHint"),

        ShowcaseArt = UI.W(host, "Img_CodexShowcaseArt"),
        BtnFullArt = UI.W(host, "Btn_CodexFullArt"),
        TxtFullArtBtn = UI.W(host, "Txt_Btn_CodexFullArt"),
        InfoPanel = UI.W(host, "Panel_CodexInfo"),
        Title = UI.W(host, "Txt_CodexTitle"),
        Tag = UI.W(host, "Txt_CodexTag"),
        Lore = UI.W(host, "Txt_CodexLore"),
        SkillTitle = UI.W(host, "Txt_CodexSkillTitle"),
        SkillDesc = UI.W(host, "Txt_CodexSkillDesc"),
        Cards = {},
    }

    for i = 0, CODEX_POOL_CAPACITY - 1 do
        local idx = i + 1
        local card = {
            box = UI.W(host, "CodexCard_" .. i),
            bg = UI.W(host, "Img_CodexBg_" .. i),
            art = UI.W(host, "Img_CodexArt_" .. i),
            tag = UI.W(host, "Txt_CodexCardTag_" .. i),
            name = UI.W(host, "Txt_CodexCardName_" .. i),
            lock = UI.W(host, "Img_CodexLock_" .. i),
            btn = UI.W(host, "Btn_CodexCard_" .. i),
        }
        Refs.Cards[idx] = card
        if card.btn then
            card.btn.OnClicked:Add(host, function()
                S.SelectedIndex = idx
                S.LastShowcasePath = ""
                RefreshGrid()
            end)
        end
    end

    if Refs.TabPets then Refs.TabPets.OnClicked:Add(host, function() SwitchTab("pets") end) end
    if Refs.TabOcc then Refs.TabOcc.OnClicked:Add(host, function() SwitchTab("occultisms") end) end
    if Refs.TabSkills then Refs.TabSkills.OnClicked:Add(host, function() SwitchTab("skills") end) end

    if Refs.BtnFullArt then
        Refs.BtnFullArt.OnClicked:Add(host, function()
            S.FullArtMode = not S.FullArtMode
            ApplyFullArtState()
        end)
    end

    S.FullArtMode = false
    S.LastShowcasePath = ""
    M.Refresh()
end

function M.Tick(dt)
    if S.ActiveTab == "skills" then return end
    S.AnimAcc = S.AnimAcc + dt
    if S.AnimAcc < 0.095 then return end
    S.AnimAcc = 0
    S.FrameIdx = S.FrameIdx + 1
    RefreshShowcase(false)
end

function M.Destruct()
    Refs = {}
    S.LastShowcasePath = ""
end

return M
