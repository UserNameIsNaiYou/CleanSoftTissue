-- UserWidget/Main/PageBattlePrep.lua - 演武布阵页(选灵宠+择对手真实配置 -> Scenario.Battle)
local UI = require "common.ui"
local Data = require "common.data"

local M = {}

local PREP_POOL_CAPACITY = 84
local Refs = {}
local S = {
    ActivePoolTab = "pets", -- "pets" | "enemies"
    HostWidget = nil,
    CurrentItems = {},
    AnimAcc = 0,
    FrameIdx = 0,
    LastHeroPath = "",
    LastPetPath = "",
    LastEnemyPath = "",
    EnemyCandidates = {},
}

local function CollapseUnimplemented()
    UI.Show(Refs.DuelOcc, false)
    UI.Show(Refs.TabTech, false)
    UI.Show(Refs.TabOcc, false)
    for _, panel in ipairs(Refs.HiddenSlots) do
        UI.Show(panel, false)
    end
end

local function BuildEnemyCandidateList()
    S.EnemyCandidates = {}
    for _, entry in ipairs(Data.Occultisms) do
        if entry.HasArt then
            table.insert(S.EnemyCandidates, entry)
        end
    end
    for _, entry in ipairs(Data.Pets) do
        if entry.HasArt and #S.EnemyCandidates < PREP_POOL_CAPACITY then
            table.insert(S.EnemyCandidates, entry)
        end
    end
end

local function RefreshRoundButtons()
    local cap = Data.State.RoundCap or 30
    UI.SetButtonActive(Refs.BtnRound10, Refs.TxtRound10, cap == 10)
    UI.SetButtonActive(Refs.BtnRound20, Refs.TxtRound20, cap == 20)
    UI.SetButtonActive(Refs.BtnRound30, Refs.TxtRound30, cap == 30)
end

local function RefreshAnimatedPreviews(force)
    local h = Data.Hero
    local hCount = math.max(1, h.IdleFrames or 1)
    local hPath = string.format("%s/%s/%04d.png", h.ArtDir, h.IdleAnim or "idle", S.FrameIdx % hCount)
    if force or hPath ~= S.LastHeroPath then
        S.LastHeroPath = hPath
        UI.SetImagePNG(Refs.DuelHero, hPath, "ui_ico_home")
    end

    local pet = Data.GetSelectedPet()
    if pet then
        local pPath = Data.GetAnimatedFramePath(pet, S.FrameIdx)
        if force or pPath ~= S.LastPetPath then
            S.LastPetPath = pPath
            UI.SetImagePNG(Refs.DuelPet, pPath, "ui_ico_home")
        end
    end

    local enemy = Data.GetSelectedEnemy()
    if enemy then
        local ePath = Data.GetAnimatedFramePath(enemy, S.FrameIdx)
        if force or ePath ~= S.LastEnemyPath then
            S.LastEnemyPath = ePath
            UI.SetImagePNG(Refs.DuelEnemy, ePath, "ui_ico_battle")
        end
    end
end

local function RefreshSummary()
    local setup = Data.BuildBattleSetup()
    local pet = Data.GetSelectedPet()
    local enemy = Data.GetSelectedEnemy()

    UI.SetText(Refs.AllyTitle, string.format("%s . %s", setup.myselfName, setup.myselfPetName))
    -- 敌方带灵宠时按 2v2 展示, 否则为 2v1 单怪
    if setup.enemyPetId and setup.enemyPetId > 0 then
        UI.SetText(Refs.EnemyTitle, string.format("对手 . %s + %s", setup.enemyName, setup.enemyPetName))
    else
        UI.SetText(Refs.EnemyTitle, string.format("对手 . %s", setup.enemyName))
    end

    local allyPower = Data.ComputePower({
        Attack = setup.myselfAttack, Defense = setup.myselfDefense,
        MaxHp = setup.myselfMaxHp, Speed = setup.myselfSpeed,
    })
    local enemyPower = Data.ComputePower({
        Attack = setup.enemyAttack, Defense = setup.enemyDefense,
        MaxHp = setup.enemyMaxHp, Speed = setup.enemySpeed,
    })
    UI.SetText(Refs.AllyPower, string.format("我方评估 %s", UI.Group(allyPower)))
    UI.SetText(Refs.EnemyPower, string.format("敌方评估 %s", UI.Group(enemyPower)))

    UI.SetImagePNG(Refs.SlotHeroImg, Data.Hero.Portrait, "ui_ico_home")
    UI.SetText(Refs.SlotHeroName, setup.myselfName)
    UI.SetText(Refs.SlotHeroSub, string.format("攻 %s . 速 %s", UI.Group(setup.myselfAttack), UI.Group(setup.myselfSpeed)))

    if pet then
        UI.SetAvatarPNG(Refs.SlotPetImg, pet.IconImage, "ui_ico_home")
        UI.SetText(Refs.SlotPetName, pet.DisplayName)
        UI.SetText(Refs.SlotPetSub, string.format("DT_Pet #%d", pet.MonsterID))
    end
    if enemy then
        UI.SetAvatarPNG(Refs.SlotEnemyImg, enemy.IconImage, "ui_ico_battle")
        UI.SetText(Refs.SlotEnemyName, enemy.DisplayName)
        UI.SetText(Refs.SlotEnemySub, string.format("血 %s . 攻 %s", UI.Group(enemy.MaxHp), UI.Group(enemy.Attack)))
    end

    UI.SetText(Refs.DetailTitle, string.format("对阵详情: %s vs %s", setup.myselfName, setup.enemyName))
    UI.SetText(Refs.DetailStats, string.format(
        "我方: 攻 %s / 防 %s / 血 %s / 速 %s   |   敌方: 攻 %s / 防 %s / 血 %s / 速 %s",
        UI.Group(setup.myselfAttack), UI.Group(setup.myselfDefense), UI.Group(setup.myselfMaxHp), UI.Group(setup.myselfSpeed),
        UI.Group(setup.enemyAttack), UI.Group(setup.enemyDefense), UI.Group(setup.enemyMaxHp), UI.Group(setup.enemySpeed)))

    RefreshRoundButtons()
    RefreshAnimatedPreviews(true)
end

local function RefreshPool()
    UI.SetButtonActive(Refs.TabPets, Refs.TxtTabPets, S.ActivePoolTab == "pets")
    UI.SetButtonActive(Refs.TabEnemies, Refs.TxtTabEnemies, S.ActivePoolTab == "enemies")

    local sourceList = {}
    if S.ActivePoolTab == "pets" then
        for _, p in ipairs(Data.Pets) do
            if p.HasArt then table.insert(sourceList, p) end
        end
    else
        sourceList = S.EnemyCandidates
    end
    S.CurrentItems = sourceList

    local selectedID = (S.ActivePoolTab == "pets") and Data.State.SelectedPetID or Data.State.SelectedEnemyID
    for i = 1, PREP_POOL_CAPACITY do
        local card = Refs.PoolCards[i]
        local item = sourceList[i]
        if card then
            UI.Show(card.box, item ~= nil)
            if item then
                local bSelected = (item.MonsterID == selectedID)
                UI.SetUITexture(card.bg, bSelected and "ui_scroll_panel_qinglu" or "ui_scroll_panel_light")
                UI.SetAvatarPNG(card.art, item.IconImage, S.ActivePoolTab == "pets" and "ui_ico_home" or "ui_ico_battle")
                UI.SetText(card.name, item.DisplayName)
                UI.SetText(card.sub, string.format("攻 %s . 防 %s . 血 %s . 速 %s",
                    UI.Group(item.Attack), UI.Group(item.Defense), UI.Group(item.MaxHp), UI.Group(item.Speed)))
                UI.Show(card.badge, bSelected)
            end
        end
    end
end

local function SwitchPoolTab(tabName)
    S.ActivePoolTab = tabName
    RefreshPool()
end

function M.Refresh()
    Data.EnsureLoaded()
    CollapseUnimplemented()
    BuildEnemyCandidateList()
    RefreshSummary()
    RefreshPool()
end

function M.Bind(host)
    S.HostWidget = host
    Refs = {
        DuelHero = UI.W(host, "Img_PrepDuelHero"),
        DuelPet = UI.W(host, "Img_PrepDuelPet"),
        DuelOcc = UI.W(host, "Img_PrepDuelOcc"),
        DuelEnemy = UI.W(host, "Img_PrepDuelEnemy"),
        AllyTitle = UI.W(host, "Txt_PrepAllyTitle"),
        EnemyTitle = UI.W(host, "Txt_PrepEnemyTitle"),
        AllyPower = UI.W(host, "Txt_PrepAllyPower"),
        EnemyPower = UI.W(host, "Txt_PrepEnemyPower"),

        SlotHeroImg = UI.W(host, "Img_PrepSlotHero"),
        SlotHeroName = UI.W(host, "Txt_PrepSlotHeroName"),
        SlotHeroSub = UI.W(host, "Txt_PrepSlotHeroSub"),
        SlotPetImg = UI.W(host, "Img_PrepSlotPet"),
        SlotPetName = UI.W(host, "Txt_PrepSlotPetName"),
        SlotPetSub = UI.W(host, "Txt_PrepSlotPetSub"),
        SlotEnemyImg = UI.W(host, "Img_PrepSlotEnemy"),
        SlotEnemyName = UI.W(host, "Txt_PrepSlotEnemyName"),
        SlotEnemySub = UI.W(host, "Txt_PrepSlotEnemySub"),

        DetailTitle = UI.W(host, "Txt_PrepDetailTitle"),
        DetailStats = UI.W(host, "Txt_PrepDetailStats"),
        BtnRound10 = UI.W(host, "Btn_PrepRound_10"),
        TxtRound10 = UI.W(host, "Txt_Btn_PrepRound_10"),
        BtnRound20 = UI.W(host, "Btn_PrepRound_20"),
        TxtRound20 = UI.W(host, "Txt_Btn_PrepRound_20"),
        BtnRound30 = UI.W(host, "Btn_PrepRound_30"),
        TxtRound30 = UI.W(host, "Txt_Btn_PrepRound_30"),

        TabPets = UI.W(host, "Btn_PrepTab_pets"),
        TxtTabPets = UI.W(host, "Txt_Btn_PrepTab_pets"),
        TabEnemies = UI.W(host, "Btn_PrepTab_enemies"),
        TxtTabEnemies = UI.W(host, "Txt_Btn_PrepTab_enemies"),
        TabTech = UI.W(host, "Btn_PrepTab_techniques"),
        TabOcc = UI.W(host, "Btn_PrepTab_occultisms"),

        HiddenSlots = {
            UI.W(host, "Panel_PrepSlotTech_0"),
            UI.W(host, "Panel_PrepSlotTech_1"),
            UI.W(host, "Panel_PrepSlotOcc_0"),
            UI.W(host, "Panel_PrepSlotOcc_1"),
        },
        PoolCards = {},
    }

    for i = 0, PREP_POOL_CAPACITY - 1 do
        local idx = i + 1
        local card = {
            box = UI.W(host, "PrepCard_" .. i),
            bg = UI.W(host, "Img_PrepBg_" .. i),
            art = UI.W(host, "Img_PrepArt_" .. i),
            name = UI.W(host, "Txt_PrepName_" .. i),
            sub = UI.W(host, "Txt_PrepSub_" .. i),
            badge = UI.W(host, "Seal_PrepEq_" .. i),
            btn = UI.W(host, "Btn_PrepCard_" .. i),
        }
        Refs.PoolCards[idx] = card
        if card.btn then
            card.btn.OnClicked:Add(host, function()
                local item = S.CurrentItems[idx]
                if not item then return end
                if S.ActivePoolTab == "pets" then
                    Data.State.SelectedPetID = item.MonsterID
                else
                    Data.State.SelectedEnemyID = item.MonsterID
                end
                Data.SaveSelection()
                RefreshSummary()
                RefreshPool()
            end)
        end
    end

    if Refs.TabPets then Refs.TabPets.OnClicked:Add(host, function() SwitchPoolTab("pets") end) end
    if Refs.TabEnemies then Refs.TabEnemies.OnClicked:Add(host, function() SwitchPoolTab("enemies") end) end

    local btnSlotPet = UI.W(host, "Btn_PrepSlotPet")
    if btnSlotPet then btnSlotPet.OnClicked:Add(host, function() SwitchPoolTab("pets") end) end
    local btnSlotEnemy = UI.W(host, "Btn_PrepSlotEnemy")
    if btnSlotEnemy then btnSlotEnemy.OnClicked:Add(host, function() SwitchPoolTab("enemies") end) end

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

    S.LastHeroPath = ""
    S.LastPetPath = ""
    S.LastEnemyPath = ""
    M.Refresh()
end

function M.Tick(dt)
    S.AnimAcc = S.AnimAcc + dt
    if S.AnimAcc < 0.09 then return end
    S.AnimAcc = 0
    S.FrameIdx = S.FrameIdx + 1
    RefreshAnimatedPreviews(false)
end

function M.Destruct()
    Refs = {}
    S.HostWidget = nil
    S.LastHeroPath = ""
    S.LastPetPath = ""
    S.LastEnemyPath = ""
end

return M
