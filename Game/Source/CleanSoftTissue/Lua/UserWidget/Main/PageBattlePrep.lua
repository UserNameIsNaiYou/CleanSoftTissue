-- UserWidget/Main/PageBattlePrep.lua - Hallmark v2.0 宋院宣卷双栏黄金分割演武配装台
local UI = require "common.ui"
local Data = require "common.data"

local M = {}

local PREP_POOL_CAPACITY = 84
local OCC_CHIP_CAPACITY = 54
local PRESET_OCCULTISM_TAGS = {
    "Battle.Occultism.123003",
    "Battle.Occultism.123004",
    "Battle.Occultism.123005",
    "Battle.Occultism.124001",
}

local Refs = {}
local S = {
    ActivePoolTab = "pets", -- "pets" | "tricks" | "occultisms" | "enemies"
    SearchQuery = "",
    HostWidget = nil,
    CurrentItems = {},
    EquippedOccs = {},
    AnimAcc = 0,
    FrameIdx = 0,
    LastHeroPath = "",
    LastPetPath = "",
    LastEnemyPath = "",
}

local function RefreshRoundButtons()
    local cap = Data.State.RoundCap or 30
    UI.SetButtonActive(Refs.BtnRound10, Refs.TxtRound10, cap == 10, UI.Theme.Qinglu, UI.Theme.Sheet, UI.Theme.Paper, UI.Theme.InkMid)
    UI.SetButtonActive(Refs.BtnRound20, Refs.TxtRound20, cap == 20, UI.Theme.Qinglu, UI.Theme.Sheet, UI.Theme.Paper, UI.Theme.InkMid)
    UI.SetButtonActive(Refs.BtnRound30, Refs.TxtRound30, cap == 30, UI.Theme.Qinglu, UI.Theme.Sheet, UI.Theme.Paper, UI.Theme.InkMid)
end

local function RefreshAnimatedPreviews(force)
    local h = Data.Hero
    local hCount = math.max(1, h.IdleFrames or 1)
    local hPath = string.format("%s/%s/%04d.png", h.ArtDir, h.IdleAnim or "idle", S.FrameIdx % hCount)
    if force or hPath ~= S.LastHeroPath then
        S.LastHeroPath = hPath
        UI.SetAvatarPNG(Refs.DuelHero, hPath, "ui_ico_home")
    end

    local pet = Data.GetSelectedPet()
    if pet then
        local pPath = Data.GetAnimatedFramePath(pet, S.FrameIdx)
        if force or pPath ~= S.LastPetPath then
            S.LastPetPath = pPath
            UI.SetAvatarPNG(Refs.DuelPet, pPath, "ui_ico_home")
        end
    end

    local enemy = Data.GetSelectedEnemy()
    if enemy then
        local ePath = Data.GetAnimatedFramePath(enemy, S.FrameIdx)
        if force or ePath ~= S.LastEnemyPath then
            S.LastEnemyPath = ePath
            UI.SetAvatarPNG(Refs.DuelEnemy, ePath, "ui_ico_battle")
        end
    end
end

local function RefreshSlotFocus()
    local petFocused = (S.ActivePoolTab == "pets")
    local trickFocused = (S.ActivePoolTab == "tricks")
    local enemyFocused = (S.ActivePoolTab == "enemies")

    UI.SetImageColor(Refs.BgSlotPet, petFocused and UI.Theme.QingluFill or UI.Theme.Clear)
    UI.Show(Refs.BarSlotPet, petFocused)

    UI.SetImageColor(Refs.BgSlotHero, trickFocused and UI.Theme.QingluFill or UI.Theme.Clear)
    UI.Show(Refs.BarSlotHero, trickFocused)

    UI.SetImageColor(Refs.BgSlotEnemy, enemyFocused and UI.Theme.SealSoft or UI.Theme.Clear)
    UI.Show(Refs.BarSlotEnemy, enemyFocused)
end

local function RefreshOccultismRibbon(setup)
    local selectedOccs = Data.GetSelectedOccultismList()
    S.EquippedOccs = selectedOccs
    local occCount = #selectedOccs
    local totalOccs = #Data.Occultisms

    UI.SetText(Refs.OccCountBadge, string.format("已携 %d / %d", occCount, totalOccs))
    UI.Show(Refs.OccEmptyHint, occCount == 0)
    UI.Show(Refs.ScrollEquippedOcc, occCount > 0)

    for i = 1, OCC_CHIP_CAPACITY do
        local chip = Refs.OccChips[i]
        local occ = selectedOccs[i]
        if chip then
            UI.Show(chip.box, occ ~= nil)
            if occ then
                UI.SetAvatarPNG(chip.icon, occ.IconPath, "ui_ico_codex")
                UI.SetText(chip.name, occ.DisplayName)
                UI.SetText(chip.timing, string.format("[%s] x", Data.GetTimingLabel(occ.TriggerTiming)))
            end
        end
    end

    local trickDesc = setup.myselfActiveTrickName or "斩仙剑诀"
    local foeOccCount = #(setup.enemyOccultismTags or {})
    local foePetText = (setup.enemyPetName and setup.enemyPetName ~= "") and setup.enemyPetName or "无"
    UI.SetText(Refs.DetailStats, string.format(
        "招式: %s  |  敌宠: %s (敌方秘术 %d 门)  |  点击上方印章可单个卸下",
        trickDesc, foePetText, foeOccCount))
end

local function RefreshSummary()
    local setup = Data.BuildBattleSetup()
    local pet = Data.GetSelectedPet()
    local trick = Data.GetSelectedTrick()
    local enemy = Data.GetSelectedEnemy()
    local occNames = setup.myselfOccultismNames or {}
    local occCount = #occNames

    local allyAtk = setup.myselfAttack + (setup.myselfPetBonusAttack or 0)
    local allyDef = setup.myselfDefense + (setup.myselfPetBonusDefense or 0)
    local allyHp = setup.myselfMaxHp + (setup.myselfPetBonusMaxHp or 0)
    local allySpd = setup.myselfSpeed
    local allyPower = Data.ComputePower({
        Attack = allyAtk,
        Defense = allyDef,
        MaxHp = allyHp,
        Speed = allySpd,
    })

    local enemyAtk = setup.enemyAttack
    local enemyDef = setup.enemyDefense
    local enemyHp = setup.enemyMaxHp
    local enemySpd = setup.enemySpeed
    local enemyPower = Data.ComputePower({
        Attack = enemyAtk,
        Defense = enemyDef,
        MaxHp = enemyHp,
        Speed = enemySpd,
    })

    -- 1. 对弈预览井
    UI.SetText(Refs.AllyTitle, string.format("%s / %s", setup.myselfName, setup.myselfPetName))
    UI.SetText(Refs.AllySub, string.format("招式: %s / 已携秘术 %d 门", trick and trick.DisplayName or "斩仙剑诀", occCount))
    UI.SetText(Refs.AllyPower, string.format("我方综合评估 %s", UI.Group(allyPower)))

    local hasFoePet = (setup.enemyPetTag and setup.enemyPetTag ~= "" and setup.enemyPetName ~= "")
    UI.Show(Refs.DuelFoePetFrame, hasFoePet)
    UI.Show(Refs.DuelFoePetImg, hasFoePet)
    if hasFoePet then
        UI.SetAvatarPNG(Refs.DuelFoePetImg, setup.enemyPetIcon, "ui_ico_battle")
        UI.SetText(Refs.EnemyTitle, string.format("%s / %s", setup.enemyName, setup.enemyPetName))
    else
        UI.SetText(Refs.EnemyTitle, setup.enemyName)
    end
    local foeTrickName = Data.GetTrickDisplayName(setup.enemyActiveTrickTag) or "普通妖击"
    local foeOccCount = #(setup.enemyOccultismTags or {})
    UI.SetText(Refs.EnemySub, string.format("敌方绝技: %s / 敌方秘术 %d 门", foeTrickName, foeOccCount))
    UI.SetText(Refs.EnemyPower, string.format("敌方综合评估 %s", UI.Group(enemyPower)))

    local allyFirst = allySpd >= enemySpd
    UI.SetText(Refs.SpeedHint, string.format("%s (速 %d:%d)", allyFirst and "我方先手" or "敌方先手", math.floor(allySpd), math.floor(enemySpd)))

    -- 2. 4格数值对比带
    UI.SetText(Refs.CmpAtkAlly, UI.Group(allyAtk))
    UI.SetText(Refs.CmpAtkFoe, UI.Group(enemyAtk))
    UI.SetText(Refs.CmpDefAlly, UI.Group(allyDef))
    UI.SetText(Refs.CmpDefFoe, UI.Group(enemyDef))
    UI.SetText(Refs.CmpHpAlly, UI.Group(allyHp))
    UI.SetText(Refs.CmpHpFoe, UI.Group(enemyHp))
    UI.SetText(Refs.CmpSpdPair, string.format("%d vs %d", math.floor(allySpd), math.floor(enemySpd)))

    -- 3. 三象核心出战槽 (灵宠 / 主动招式 / 挑战强敌)
    if pet then
        UI.SetAvatarPNG(Refs.SlotPetImg, pet.IconImage, "ui_ico_home")
        UI.SetText(Refs.SlotPetQuality, string.format("品阶 %d", pet.Quality or 1))
        UI.SetText(Refs.SlotPetName, pet.DisplayName)
        UI.SetText(Refs.SlotPetSub, string.format("攻+%d 防+%d / 每%d回合",
            math.floor(pet.BonusAttack or 0), math.floor(pet.BonusDefense or 0), pet.ActionIntervalRounds or 1))
    end

    UI.SetAvatarPNG(Refs.SlotHeroImg, trick and trick.IconPath or Data.Hero.Portrait, "ui_ico_loadout")
    UI.SetText(Refs.SlotHeroName, trick and trick.DisplayName or "斩仙剑诀")
    local trickPct = trick and math.floor(((trick.DamageMultiplierBps or 10000) / 100) + 0.5) or 180
    UI.SetText(Refs.SlotHeroSub, string.format("倍率 %d%% / 满怒释放", trickPct))

    if enemy then
        UI.SetAvatarPNG(Refs.SlotEnemyImg, enemy.IconImage, "ui_ico_battle")
        UI.SetText(Refs.SlotEnemyBadge, enemy.bIsBoss and "妖王" or string.format("品阶 %d", enemy.Quality or 1))
        UI.SetText(Refs.SlotEnemyName, enemy.DisplayName)
        UI.SetText(Refs.SlotEnemySub, string.format("血 %s / 攻 %s", UI.Group(enemy.MaxHp), UI.Group(enemy.Attack)))
    end

    RefreshSlotFocus()
    RefreshOccultismRibbon(setup)
    RefreshRoundButtons()
    RefreshAnimatedPreviews(true)
end

local function SetCatalogTabVisual(bg, bar, txt, label, bActive)
    UI.SetImageColor(bg, bActive and UI.Theme.Sheet or UI.Theme.Clear)
    UI.Show(bar, bActive)
    UI.SetText(txt, label)
    UI.SetTextColor(txt, bActive and UI.Theme.Seal or UI.Theme.InkMid)
end

local function MatchesSearch(item, query)
    if query == "" then return true end
    local q = string.lower(query)
    local name = string.lower(tostring(item.DisplayName or ""))
    local tag = string.lower(tostring(item.TagName or ""))
    local desc = string.lower(tostring(item.Description or ""))
    return string.find(name, q, 1, true) ~= nil
        or string.find(tag, q, 1, true) ~= nil
        or string.find(desc, q, 1, true) ~= nil
end

local function RefreshPool()
    SetCatalogTabVisual(Refs.BgTabPets, Refs.BarTabPets, Refs.TxtTabPets, string.format("选灵宠 (%d)", #Data.Pets), S.ActivePoolTab == "pets")
    SetCatalogTabVisual(Refs.BgTabTech, Refs.BarTabTech, Refs.TxtTabTech, string.format("选招式 (%d)", #Data.ActiveTricks), S.ActivePoolTab == "tricks")
    SetCatalogTabVisual(Refs.BgTabOcc, Refs.BarTabOcc, Refs.TxtTabOcc, string.format("选秘术 (%d)", #Data.Occultisms), S.ActivePoolTab == "occultisms")
    SetCatalogTabVisual(Refs.BgTabEnemies, Refs.BarTabEnemies, Refs.TxtTabEnemies, string.format("择强敌 (%d)", #Data.Enemies), S.ActivePoolTab == "enemies")

    local rawList = {}
    if S.ActivePoolTab == "pets" then
        rawList = Data.Pets
        UI.SetText(Refs.PoolHint, "单选 1 只随行灵宠")
    elseif S.ActivePoolTab == "tricks" then
        rawList = Data.ActiveTricks
        UI.SetText(Refs.PoolHint, "单选 1 门主动招式 (满怒触发)")
    elseif S.ActivePoolTab == "occultisms" then
        rawList = Data.Occultisms
        UI.SetText(Refs.PoolHint, "可多选任意数量秘术")
    else
        rawList = Data.Enemies
        UI.SetText(Refs.PoolHint, "单选 1 位挑战对手")
    end

    local filtered = {}
    local query = (S.SearchQuery or ""):match("^%s*(.-)%s*$") or ""
    for _, item in ipairs(rawList) do
        if MatchesSearch(item, query) then
            filtered[#filtered + 1] = item
        end
    end
    S.CurrentItems = filtered
    UI.SetText(Refs.CatalogCount, string.format("共 %d 项", #filtered))

    for i = 1, PREP_POOL_CAPACITY do
        local card = Refs.PoolCards[i]
        local item = filtered[i]
        if card then
            UI.Show(card.box, item ~= nil)
            if item then
                local bSelected = false
                local bEnemyTab = (S.ActivePoolTab == "enemies")
                local badgeLabel = "点选装配"
                if S.ActivePoolTab == "pets" then
                    bSelected = (item.TagName == Data.State.SelectedPetTag)
                    badgeLabel = bSelected and "已出战" or "点选出战"
                    UI.SetAvatarPNG(card.art, item.IconImage, "ui_ico_home")
                    UI.SetText(card.name, string.format("%s (品阶%d)", item.DisplayName, item.Quality or 1))
                    UI.SetText(card.sub, string.format("攻+%d 防+%d 血+%d / %s",
                        math.floor(item.BonusAttack or 0), math.floor(item.BonusDefense or 0),
                        math.floor(item.BonusMaxHP or 0), Data.GetPetTrickDescription(item)))
                elseif S.ActivePoolTab == "tricks" then
                    bSelected = (item.TagName == Data.State.SelectedTrickTag)
                    badgeLabel = bSelected and "已装配" or "装配招式"
                    UI.SetAvatarPNG(card.art, item.IconPath, "ui_ico_loadout")
                    UI.SetText(card.name, item.DisplayName)
                    UI.SetText(card.sub, item.Description or "满怒主动招式")
                elseif S.ActivePoolTab == "occultisms" then
                    bSelected = Data.IsOccultismSelected(item.TagName)
                    badgeLabel = bSelected and "已携 x" or "+ 携带"
                    UI.SetAvatarPNG(card.art, item.IconPath, "ui_ico_codex")
                    UI.SetText(card.name, string.format("%s (品阶%d)", item.DisplayName, item.Quality or 1))
                    UI.SetText(card.sub, string.format("[%s] %s", Data.GetTimingLabel(item.TriggerTiming), item.Description or ""))
                else
                    bSelected = (item.TagName == Data.State.SelectedEnemyTag)
                    badgeLabel = bSelected and "当前对手" or "择为对手"
                    UI.SetAvatarPNG(card.art, item.IconImage, "ui_ico_battle")
                    local prefix = item.bIsBoss and "[妖王] " or ""
                    UI.SetText(card.name, prefix .. item.DisplayName)
                    UI.SetText(card.sub, string.format("攻 %s / 防 %s / 血 %s / 速 %s",
                        UI.Group(item.Attack), UI.Group(item.Defense), UI.Group(item.MaxHp), UI.Group(item.Speed)))
                end

                local rowBg = UI.Theme.Clear
                if bSelected then
                    rowBg = bEnemyTab and UI.Theme.SealSoft or UI.Theme.QingluFill
                end
                UI.SetImageColor(card.bg, rowBg)

                UI.Show(card.badge, true)
                local badgeFill = UI.Theme.Paper
                local badgeTxtColor = UI.Theme.InkDim
                if bSelected then
                    badgeFill = bEnemyTab and UI.Theme.Seal or UI.Theme.Qinglu
                    badgeTxtColor = UI.Theme.Sheet
                end
                UI.SetImageColor(card.badgeBg, badgeFill)
                UI.SetText(card.badgeTxt, badgeLabel)
                UI.SetTextColor(card.badgeTxt, badgeTxtColor)
            end
        end
    end
end

local function SwitchPoolTab(tabName)
    S.ActivePoolTab = tabName
    RefreshSlotFocus()
    RefreshPool()
end

function M.Refresh()
    Data.EnsureLoaded()
    RefreshSummary()
    RefreshPool()
end

function M.Bind(host)
    S.HostWidget = host
    Refs = {
        DuelHero = UI.W(host, "Img_PrepDuelHero"),
        DuelPet = UI.W(host, "Img_PrepDuelPet"),
        DuelEnemy = UI.W(host, "Img_PrepDuelEnemy"),
        DuelFoePetFrame = UI.W(host, "Frame_PrepDuelFoePet"),
        DuelFoePetImg = UI.W(host, "Img_PrepDuelFoePet"),
        AllyTitle = UI.W(host, "Txt_PrepAllyTitle"),
        AllySub = UI.W(host, "Txt_PrepAllySub"),
        EnemyTitle = UI.W(host, "Txt_PrepEnemyTitle"),
        EnemySub = UI.W(host, "Txt_PrepEnemySub"),
        AllyPower = UI.W(host, "Txt_PrepAllyPower"),
        EnemyPower = UI.W(host, "Txt_PrepEnemyPower"),
        SpeedHint = UI.W(host, "Txt_PrepSpeedHint"),

        CmpAtkAlly = UI.W(host, "Txt_CmpAtkAlly"),
        CmpAtkFoe = UI.W(host, "Txt_CmpAtkFoe"),
        CmpDefAlly = UI.W(host, "Txt_CmpDefAlly"),
        CmpDefFoe = UI.W(host, "Txt_CmpDefFoe"),
        CmpHpAlly = UI.W(host, "Txt_CmpHpAlly"),
        CmpHpFoe = UI.W(host, "Txt_CmpHpFoe"),
        CmpSpdPair = UI.W(host, "Txt_CmpSpdPair"),

        BgSlotPet = UI.W(host, "Bg_PrepSlotPet"),
        BarSlotPet = UI.W(host, "Bar_PrepSlotPet"),
        SlotPetQuality = UI.W(host, "Txt_PrepSlotPetQuality"),
        SlotPetImg = UI.W(host, "Img_PrepSlotPet"),
        SlotPetName = UI.W(host, "Txt_PrepSlotPetName"),
        SlotPetSub = UI.W(host, "Txt_PrepSlotPetSub"),

        BgSlotHero = UI.W(host, "Bg_PrepSlotHero"),
        BarSlotHero = UI.W(host, "Bar_PrepSlotHero"),
        SlotHeroImg = UI.W(host, "Img_PrepSlotHero"),
        SlotHeroName = UI.W(host, "Txt_PrepSlotHeroName"),
        SlotHeroSub = UI.W(host, "Txt_PrepSlotHeroSub"),

        BgSlotEnemy = UI.W(host, "Bg_PrepSlotEnemy"),
        BarSlotEnemy = UI.W(host, "Bar_PrepSlotEnemy"),
        SlotEnemyBadge = UI.W(host, "Txt_PrepSlotEnemyBadge"),
        SlotEnemyImg = UI.W(host, "Img_PrepSlotEnemy"),
        SlotEnemyName = UI.W(host, "Txt_PrepSlotEnemyName"),
        SlotEnemySub = UI.W(host, "Txt_PrepSlotEnemySub"),

        OccCountBadge = UI.W(host, "Txt_OccCountBadge"),
        OccEmptyHint = UI.W(host, "Txt_OccEmptyHint"),
        ScrollEquippedOcc = UI.W(host, "Scroll_EquippedOcc"),
        DetailStats = UI.W(host, "Txt_PrepDetailStats"),
        BtnOccPreset4 = UI.W(host, "Btn_OccPreset4"),
        BtnOccSelectAll = UI.W(host, "Btn_OccSelectAll"),
        BtnOccClear = UI.W(host, "Btn_OccClear"),

        BtnRound10 = UI.W(host, "Btn_PrepRound_10"),
        TxtRound10 = UI.W(host, "Txt_Btn_PrepRound_10"),
        BtnRound20 = UI.W(host, "Btn_PrepRound_20"),
        TxtRound20 = UI.W(host, "Txt_Btn_PrepRound_20"),
        BtnRound30 = UI.W(host, "Btn_PrepRound_30"),
        TxtRound30 = UI.W(host, "Txt_Btn_PrepRound_30"),

        BgTabPets = UI.W(host, "Bg_PrepTab_pets"),
        BarTabPets = UI.W(host, "Bar_PrepTab_pets"),
        TabPets = UI.W(host, "Btn_PrepTab_pets"),
        TxtTabPets = UI.W(host, "Txt_Btn_PrepTab_pets"),

        BgTabTech = UI.W(host, "Bg_PrepTab_techniques"),
        BarTabTech = UI.W(host, "Bar_PrepTab_techniques"),
        TabTech = UI.W(host, "Btn_PrepTab_techniques"),
        TxtTabTech = UI.W(host, "Txt_Btn_PrepTab_techniques"),

        BgTabOcc = UI.W(host, "Bg_PrepTab_occultisms"),
        BarTabOcc = UI.W(host, "Bar_PrepTab_occultisms"),
        TabOcc = UI.W(host, "Btn_PrepTab_occultisms"),
        TxtTabOcc = UI.W(host, "Txt_Btn_PrepTab_occultisms"),

        BgTabEnemies = UI.W(host, "Bg_PrepTab_enemies"),
        BarTabEnemies = UI.W(host, "Bar_PrepTab_enemies"),
        TabEnemies = UI.W(host, "Btn_PrepTab_enemies"),
        TxtTabEnemies = UI.W(host, "Txt_Btn_PrepTab_enemies"),

        PoolHint = UI.W(host, "Txt_PrepPoolHint"),
        CatalogCount = UI.W(host, "Txt_PrepCatalogCount"),
        SearchInput = UI.W(host, "Input_PrepSearch"),

        OccChips = {},
        PoolCards = {},
    }

    for i = 0, OCC_CHIP_CAPACITY - 1 do
        local idx = i + 1
        local chip = {
            box = UI.W(host, "OccChip_" .. i),
            icon = UI.W(host, "Img_OccChipIcon_" .. i),
            name = UI.W(host, "Txt_OccChipName_" .. i),
            timing = UI.W(host, "Txt_OccChipTiming_" .. i),
            btn = UI.W(host, "Btn_OccChip_" .. i),
        }
        Refs.OccChips[idx] = chip
        if chip.btn then
            chip.btn.OnClicked:Add(host, function()
                local occ = S.EquippedOccs[idx]
                if not occ then return end
                Data.ToggleOccultism(occ.TagName)
                Data.SaveSelection()
                RefreshSummary()
                RefreshPool()
            end)
        end
    end

    for i = 0, PREP_POOL_CAPACITY - 1 do
        local idx = i + 1
        local card = {
            box = UI.W(host, "PrepCard_" .. i),
            bg = UI.W(host, "Img_PrepBg_" .. i),
            art = UI.W(host, "Img_PrepArt_" .. i),
            name = UI.W(host, "Txt_PrepName_" .. i),
            sub = UI.W(host, "Txt_PrepSub_" .. i),
            badge = UI.W(host, "Seal_PrepEq_" .. i),
            badgeBg = UI.W(host, "Bg_PrepEq_" .. i),
            badgeTxt = UI.W(host, "Txt_PrepEq_" .. i),
            btn = UI.W(host, "Btn_PrepCard_" .. i),
        }
        Refs.PoolCards[idx] = card
        if card.btn then
            card.btn.OnClicked:Add(host, function()
                local item = S.CurrentItems[idx]
                if not item then return end
                if S.ActivePoolTab == "pets" then
                    Data.State.SelectedPetTag = item.TagName
                elseif S.ActivePoolTab == "tricks" then
                    Data.State.SelectedTrickTag = item.TagName
                elseif S.ActivePoolTab == "occultisms" then
                    Data.ToggleOccultism(item.TagName)
                else
                    Data.State.SelectedEnemyTag = item.TagName
                end
                Data.SaveSelection()
                RefreshSummary()
                RefreshPool()
            end)
        end
    end

    if Refs.TabPets then Refs.TabPets.OnClicked:Add(host, function() SwitchPoolTab("pets") end) end
    if Refs.TabTech then Refs.TabTech.OnClicked:Add(host, function() SwitchPoolTab("tricks") end) end
    if Refs.TabOcc then Refs.TabOcc.OnClicked:Add(host, function() SwitchPoolTab("occultisms") end) end
    if Refs.TabEnemies then Refs.TabEnemies.OnClicked:Add(host, function() SwitchPoolTab("enemies") end) end

    local btnSlotPet = UI.W(host, "Btn_PrepSlotPet")
    if btnSlotPet then btnSlotPet.OnClicked:Add(host, function() SwitchPoolTab("pets") end) end
    local btnSlotHero = UI.W(host, "Btn_PrepSlotHero")
    if btnSlotHero then btnSlotHero.OnClicked:Add(host, function() SwitchPoolTab("tricks") end) end
    local btnSlotEnemy = UI.W(host, "Btn_PrepSlotEnemy")
    if btnSlotEnemy then btnSlotEnemy.OnClicked:Add(host, function() SwitchPoolTab("enemies") end) end

    if Refs.BtnOccPreset4 then
        Refs.BtnOccPreset4.OnClicked:Add(host, function()
            Data.State.SelectedOccultismTags = {}
            for _, tag in ipairs(PRESET_OCCULTISM_TAGS) do
                if Data.OccultismsByTag[tag] then
                    Data.State.SelectedOccultismTags[tag] = true
                end
            end
            S.ActivePoolTab = "occultisms"
            Data.SaveSelection()
            RefreshSummary()
            RefreshPool()
        end)
    end
    if Refs.BtnOccSelectAll then
        Refs.BtnOccSelectAll.OnClicked:Add(host, function()
            Data.State.SelectedOccultismTags = {}
            for _, occ in ipairs(Data.Occultisms) do
                Data.State.SelectedOccultismTags[occ.TagName] = true
            end
            S.ActivePoolTab = "occultisms"
            Data.SaveSelection()
            RefreshSummary()
            RefreshPool()
        end)
    end
    if Refs.BtnOccClear then
        Refs.BtnOccClear.OnClicked:Add(host, function()
            Data.State.SelectedOccultismTags = {}
            Data.SaveSelection()
            RefreshSummary()
            RefreshPool()
        end)
    end

    if Refs.SearchInput and Refs.SearchInput.OnTextChanged then
        pcall(function()
            Refs.SearchInput.OnTextChanged:Add(host, function(newText)
                S.SearchQuery = tostring(newText or "")
                RefreshPool()
            end)
        end)
    end

    local function BindRoundBtn(btn, capVal)
        if btn then
            btn.OnClicked:Add(host, function()
                Data.State.RoundCap = capVal
                Data.SaveSelection()
                RefreshRoundButtons()
            end)
        end
    end
    BindRoundBtn(Refs.BtnRound10, 10)
    BindRoundBtn(Refs.BtnRound20, 20)
    BindRoundBtn(Refs.BtnRound30, 30)

    local btnEnterCombat = UI.W(host, "Btn_EnterCombat")
    if btnEnterCombat then
        btnEnterCombat.OnClicked:Add(host, function()
            UI.PendingBattleSetup = Data.BuildBattleSetup()
            UI.RequestedMainTab = "battle"
            UI.SwitchScenario(host, "Scenario.Battle")
        end)
    end

    S.SearchQuery = ""
    S.LastHeroPath = ""
    S.LastPetPath = ""
    S.LastEnemyPath = ""
    M.Refresh()
end

function M.Tick(dt)
    if Refs.SearchInput and Refs.SearchInput.GetText then
        local currentSearch = tostring(Refs.SearchInput:GetText() or "")
        if currentSearch ~= S.SearchQuery then
            S.SearchQuery = currentSearch
            RefreshPool()
        end
    end

    S.AnimAcc = S.AnimAcc + dt
    if S.AnimAcc < 0.09 then return end
    S.AnimAcc = 0
    S.FrameIdx = S.FrameIdx + 1
    RefreshAnimatedPreviews(false)
end

function M.Destruct()
    Refs = {}
    S.HostWidget = nil
    S.CurrentItems = {}
    S.EquippedOccs = {}
    S.SearchQuery = ""
    S.LastHeroPath = ""
    S.LastPetPath = ""
    S.LastEnemyPath = ""
end

return M
