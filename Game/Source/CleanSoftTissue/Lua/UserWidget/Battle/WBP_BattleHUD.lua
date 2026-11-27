-- WBP_BattleHUD.lua - 枯墨留白.千里江山实战水墨演武HUD
-- 职责: 将PageBattlePrep传入的对阵配置写入ScenarioBattle, 驱动真实GAS+行动队列演武并做分步回放表现
local M = UnLua.Class()
local UI = require "common.ui"
local Data = require "common.data"

local SPEED_OPTIONS = { 1, 2, 4 }

local S = {
    bBound = false,
    bLogVisible = false,
    bPaused = false,
    SpeedIndex = 1,

    AllyTargetPct = 1.0,
    AllyTrailPct = 1.0,
    FoeTargetPct = 1.0,
    FoeTrailPct = 1.0,
    TrailDelayTimer = 0,

    QAllyTargetProg = 0.88,
    QAllyVisProg = 0.88,
    QFoeTargetProg = 0.35,
    QFoeVisProg = 0.35,

    PlaybackEvents = {},
    PlaybackIndex = 0,
    bPlaying = false,
    StepTimer = 0,

    VfxTimer = 0,
    DmgTimer = 0,
    LungeTeam = nil,
    LungeTimer = 0,

    AnimAcc = 0,
    FrameIdx = 0,
    LastHeroFrame = "",
    LastPetFrame = "",
    LastFoeFrame = "",

    Setup = nil,
}
local Refs = {}

local function Clamp01(v)
    if v < 0 then return 0 end
    if v > 1 then return 1 end
    return v
end

local function SetLogPanelVisible(visible)
    S.bLogVisible = visible and true or false
    UI.Show(Refs.LogPanel, S.bLogVisible)
    UI.SetText(Refs.TxtLogToggle, S.bLogVisible and "笔录战报 ▼" or "笔录战报 ▲")
end

local function RefreshBattleLogs()
    local notices = UI.GetRecentNotices(8)
    local hasLines = #notices > 0
    UI.Show(Refs.LogEmpty, not hasLines)
    for i = 1, 8 do
        UI.SetText(Refs.LogLines[i], notices[i] or "")
    end
end

local function PushLog(msg)
    UI.Notify(msg)
    RefreshBattleLogs()
end

local function ApplyTimeDilation(self)
    local world = self and self:GetWorld() or nil
    local speed = SPEED_OPTIONS[S.SpeedIndex] or 1
    if world then
        UE.UGameplayStatics.SetGlobalTimeDilation(world, speed)
        UE.UGameplayStatics.SetGamePaused(world, S.bPaused)
    end
    UI.SetText(Refs.SpeedText, string.format("倍速 ×%d", speed))
    UI.SetText(Refs.PauseText, S.bPaused and "继续" or "暂停")
end

local function UpdateQueuePositions()
    local function placePin(panel, prog)
        if not panel or not panel.Slot then return end
        local p = Clamp01(prog)
        local x = 40 + p * 680 - 34
        local y = 72 + math.sin(p * math.pi * 2.0) * 9.0
        panel.Slot:SetPosition(UE.FVector2D(x, y))
    end
    placePin(Refs.QAlly, S.QAllyVisProg)
    placePin(Refs.QFoe, S.QFoeVisProg)
end

local function RefreshHealthWidgets(allyHp, allyMaxHp, foeHp, foeMaxHp)
    local aMax = math.max(1, allyMaxHp or 1)
    local fMax = math.max(1, foeMaxHp or 1)
    local aCur = math.max(0, math.min(aMax, allyHp or aMax))
    local fCur = math.max(0, math.min(fMax, foeHp or fMax))
    local aPct = aCur / aMax
    local fPct = fCur / fMax

    if aPct < S.AllyTargetPct then
        S.TrailDelayTimer = 0.24
    elseif aPct > S.AllyTrailPct then
        S.AllyTrailPct = aPct
    end
    if fPct < S.FoeTargetPct then
        S.TrailDelayTimer = 0.24
    elseif fPct > S.FoeTrailPct then
        S.FoeTrailPct = fPct
    end

    S.AllyTargetPct = aPct
    S.FoeTargetPct = fPct

    UI.SetText(Refs.HeroHp, string.format("%s / %s", UI.Group(aCur), UI.Group(aMax)))
    UI.SetText(Refs.HeroPct, string.format("%d%%", math.floor(aPct * 100 + 0.5)))
    if Refs.HeroBar then Refs.HeroBar:SetPercent(aPct) end

    UI.SetText(Refs.FoeHp, string.format("%s / %s", UI.Group(fCur), UI.Group(fMax)))
    UI.SetText(Refs.FoePct, string.format("%d%%", math.floor(fPct * 100 + 0.5)))
    if Refs.FoeBar then Refs.FoeBar:SetPercent(fPct) end
end

local function RefreshStageSprites(force)
    local h = Data.Hero
    local hPath = string.format("%s/%s/%04d.png", h.ArtDir, h.IdleAnim or "idle", S.FrameIdx % math.max(1, h.IdleFrames or 1))
    if force or hPath ~= S.LastHeroFrame then
        S.LastHeroFrame = hPath
        UI.SetImagePNG(Refs.StageHero, hPath, "ui_ico_home")
    end

    local setup = S.Setup
    if setup and setup.myselfPetId then
        local pet = Data.MonstersByID[setup.myselfPetId]
        if pet then
            local pPath = Data.GetAnimatedFramePath(pet, S.FrameIdx)
            if force or pPath ~= S.LastPetFrame then
                S.LastPetFrame = pPath
                UI.SetImagePNG(Refs.StageAllyPet, pPath, "ui_ico_home")
            end
        end
    end

    if setup and setup.enemyEntry then
        local ePath = Data.GetAnimatedFramePath(setup.enemyEntry, S.FrameIdx)
        if force or ePath ~= S.LastFoeFrame then
            S.LastFoeFrame = ePath
            UI.SetImagePNG(Refs.StageFoe, ePath, "ui_ico_battle")
        end
    end
end

-- 将PageBattlePrep传入配置或默认配置同步给ScenarioBattle
local function ApplyBattleSetupToScenario(self)
    Data.EnsureLoaded()
    local setup = UI.PendingBattleSetup or Data.BuildBattleSetup()
    S.Setup = setup

    local battleScenario = UI.ActiveScenario(self)
    if battleScenario and battleScenario.SetupBattleTeams then
        battleScenario:SetupBattleTeams(
            setup.myselfName,
            setup.myselfCharTag or "Unit.Spine.Character.Friendly",
            setup.myselfPetTag or "Unit.Spine.Pet.Fly",
            setup.myselfAttack, setup.myselfDefense, setup.myselfMaxHp, setup.myselfSpeed,
            setup.myselfFinalBonus or 0, setup.myselfFinalReduction or 0,
            setup.enemyName,
            setup.enemyCharTag or "Unit.Spine.Character.Enemy",
            setup.enemyPetTag or "",
            setup.enemyAttack, setup.enemyDefense, setup.enemyMaxHp, setup.enemySpeed,
            setup.roundCap or 30
        )
    end
end

local function RefreshInitialHeader(self)
    local battleScenario = UI.ActiveScenario(self)
    local startData = battleScenario and battleScenario:GetStartBattleData() or nil
    local maxRound = (startData and startData.RoundCap and startData.RoundCap > 0) and startData.RoundCap or (S.Setup and S.Setup.roundCap or 30)

    UI.SetText(Refs.RoundText, "01")
    UI.SetText(Refs.RoundCapText, string.format("/ %d", maxRound))
    UI.SetText(Refs.StatusText, S.bPaused and "已暂停" or "蓄势待发")
    UI.SetText(Refs.SkillBannerText, "[ 蓄势待发 ]")

    local allyName = (S.Setup and S.Setup.myselfName) or "无名剑修"
    local foeName = (S.Setup and S.Setup.enemyName) or "大孔雀明王"
    local aAtk = S.Setup and S.Setup.myselfAttack or 2400
    local aDef = S.Setup and S.Setup.myselfDefense or 860
    local aHp = S.Setup and S.Setup.myselfMaxHp or 12000
    local aSpd = S.Setup and S.Setup.myselfSpeed or 320
    local fAtk = S.Setup and S.Setup.enemyAttack or 1980
    local fDef = S.Setup and S.Setup.enemyDefense or 1120
    local fHp = S.Setup and S.Setup.enemyMaxHp or 11200
    local fSpd = S.Setup and S.Setup.enemySpeed or 210

    if startData and startData.TeamDatas then
        local aData = startData.TeamDatas:Find(UE.EBattleTeam.Myself)
        local eData = startData.TeamDatas:Find(UE.EBattleTeam.Enemy)
        if aData then
            --UnLua把FName推成字符串, 只能用tostring取名
            local nm = tostring(aData.UnitName or "")
            if nm ~= "" then allyName = nm end
            if aData.Attributes then
                aAtk = aData.Attributes.Attack or aAtk
                aDef = aData.Attributes.Defense or aDef
                aHp = aData.Attributes.MaxHp or aHp
                aSpd = aData.Attributes.Speed or aSpd
            end
        end
        if eData then
            local nm = tostring(eData.UnitName or "")
            if nm ~= "" then foeName = nm end
            if eData.Attributes then
                fAtk = eData.Attributes.Attack or fAtk
                fDef = eData.Attributes.Defense or fDef
                fHp = eData.Attributes.MaxHp or fHp
                fSpd = eData.Attributes.Speed or fSpd
            end
        end
    end

    UI.SetText(Refs.HeroName, allyName)
    UI.SetText(Refs.HeroTag, string.format("攻 %s . 防 %s . 速 %s", UI.Group(aAtk), UI.Group(aDef), UI.Group(aSpd)))
    UI.SetText(Refs.FoeName, foeName)
    UI.SetText(Refs.FoeTag, string.format("攻 %s . 防 %s . 速 %s", UI.Group(fAtk), UI.Group(fDef), UI.Group(fSpd)))

    S.AllyTargetPct = 1.0
    S.AllyTrailPct = 1.0
    S.FoeTargetPct = 1.0
    S.FoeTrailPct = 1.0
    if Refs.HeroTrailBar then Refs.HeroTrailBar:SetPercent(1.0) end
    if Refs.FoeTrailBar then Refs.FoeTrailBar:SetPercent(1.0) end
    RefreshHealthWidgets(aHp, aHp, fHp, fHp)

    -- 同步立绘/头像与灵宠小标(敌方无宠则隐藏)
    UI.SetImagePNG(Refs.HeroAvatar, Data.Hero.Portrait, "ui_ico_home")
    UI.SetImagePNG(Refs.QAllyAvatar, Data.Hero.Portrait, "ui_ico_home")

    local enemyIcon = S.Setup and S.Setup.enemyIcon or ""
    UI.SetAvatarPNG(Refs.FoeAvatar, enemyIcon, "ui_ico_battle")
    UI.SetAvatarPNG(Refs.QFoeAvatar, enemyIcon, "ui_ico_battle")

    local hasAllyPet = (S.Setup and S.Setup.myselfPetIcon and S.Setup.myselfPetIcon ~= "")
    UI.Show(Refs.AllyPetBadge, hasAllyPet)
    UI.Show(Refs.StageAllyPet, hasAllyPet)
    if hasAllyPet then
        UI.SetAvatarPNG(Refs.HeroPetAvatar, S.Setup.myselfPetIcon, "ui_ico_home")
        UI.SetText(Refs.HeroPetName, S.Setup.myselfPetName or "灵宠")
    end

    -- 未做实体的战中占位控件保持Collapsed
    UI.Show(Refs.FoePetBadge, false)
    UI.Show(Refs.StageAllyOcc, false)
    UI.Show(Refs.StageFoePet, false)
    UI.Show(Refs.QAllyPet, false)
    UI.Show(Refs.QFoePet, false)

    S.QAllyTargetProg = (aSpd >= fSpd) and 0.88 or 0.55
    S.QAllyVisProg = S.QAllyTargetProg
    S.QFoeTargetProg = (fSpd > aSpd) and 0.88 or 0.42
    S.QFoeVisProg = S.QFoeTargetProg
    UpdateQueuePositions()
    RefreshStageSprites(true)
end

local function ShowBattleResultModal(reasonEnum, winnerEnum, endRound, maxRound)
    local badge = "完"
    local title = "演武结束"
    if reasonEnum == UE.EBattleEndReason.Success then
        badge = "大捷"
        title = "斩妖除魔 . 大获全胜"
    elseif reasonEnum == UE.EBattleEndReason.Fail then
        badge = "惜败"
        title = "气海受创 . 败阵而归"
    elseif reasonEnum == UE.EBattleEndReason.Timeout then
        badge = "超时"
        title = "缠斗未决 . 回合耗尽"
    elseif reasonEnum == UE.EBattleEndReason.Aborted then
        badge = "收剑"
        title = "主动收剑 . 退出演武"
    elseif reasonEnum == UE.EBattleEndReason.Error then
        badge = "异常"
        title = "流程校验异常"
    end

    UI.SetText(Refs.ResultBadge, badge)
    UI.SetText(Refs.ResultTitle, title)
    UI.SetText(Refs.ResultDetail, string.format("第 %02d / %d 回合结算", endRound or 1, maxRound or 30))
    UI.SetText(Refs.StatusText, badge)
    UI.Show(Refs.ResultOverlay, true)
end

local function TriggerStepFeedback(ev)
    local roundNum = math.max(1, ev.Round or 1)
    local maxR = math.max(1, ev.MaxRound or 30)
    UI.SetText(Refs.RoundText, string.format("%02d", roundNum))
    UI.SetText(Refs.RoundCapText, string.format("/ %d", maxR))

    if ev.bIsBattleEnd then
        S.bPlaying = false
        RefreshHealthWidgets(ev.MyselfHp, math.max(1, ev.MyselfMaxHp), ev.EnemyHp, math.max(1, ev.EnemyMaxHp))
        S.QAllyTargetProg = ev.MyselfQueueProgress or 0
        S.QFoeTargetProg = ev.EnemyQueueProgress or 0
        PushLog(string.format("[终局] 第%02d回合 原因=%d 胜方=%d", roundNum, tonumber(ev.EndReason) or 0, tonumber(ev.Winner) or 0))
        ShowBattleResultModal(ev.EndReason, ev.Winner, roundNum, maxR)
        return
    end

    local bMyselfAct = (ev.ActorTeam == UE.EBattleTeam.Myself)
    --UnLua把FName推成字符串, 空名回退到阵营标签
    local actorName = tostring(ev.ActorName or "")
    local actorLabel = actorName ~= "" and actorName or (bMyselfAct and "我方" or "敌方")
    local targetLabel = bMyselfAct and (S.Setup and S.Setup.enemyName or "敌方") or (S.Setup and S.Setup.myselfName or "我方")
    local dmg = math.floor((ev.DamageDealt or 0) + 0.5)

    UI.SetText(Refs.StatusText, string.format("%s 出手", actorLabel))
    UI.SetText(Refs.SkillBannerText, string.format("[ %s . 普通剑击 ]", actorLabel))

    -- 更新真实ActionQueue推进位置与血量
    S.QAllyTargetProg = ev.MyselfQueueProgress or 0
    S.QFoeTargetProg = ev.EnemyQueueProgress or 0
    RefreshHealthWidgets(ev.MyselfHp, ev.MyselfMaxHp, ev.EnemyHp, ev.EnemyMaxHp)

    -- 目标受击飘字与剑气斩击特效
    if Refs.DamageText and Refs.DamageText.Slot then
        Refs.DamageText.Slot:SetPosition(UE.FVector2D(bMyselfAct and 1280 or 290, 250))
        UI.SetText(Refs.DamageText, "-" .. UI.Group(dmg))
        UI.Show(Refs.DamageText, true)
    end
    if Refs.SlashVfx and Refs.SlashVfx.Slot then
        Refs.SlashVfx.Slot:SetPosition(UE.FVector2D(bMyselfAct and 1360 or 370, 420))
        UI.Show(Refs.SlashVfx, true)
    end

    S.LungeTeam = ev.ActorTeam
    S.LungeTimer = 0.36
    S.VfxTimer = 0.28
    S.DmgTimer = 0.68

    PushLog(string.format("[R%02d] %s 击中 %s (-%s), 敌血 %s / 我血 %s",
        roundNum, actorLabel, targetLabel, UI.Group(dmg), UI.Group(ev.EnemyHp), UI.Group(ev.MyselfHp)))
end

-- 执行真实C++ GAS+队列战斗并启动步骤回放
local function StartNewBattle(self)
    local battleScenario = UI.ActiveScenario(self)
    if not battleScenario then
        UE.UCleanSoftTissueLogLibrary.Log(2, 1, "WBP_BattleHUD::StartNewBattle no active battle scenario")
        return
    end

    S.bPaused = false
    ApplyTimeDilation(self)
    UI.Show(Refs.ResultOverlay, false)
    UI.Show(Refs.SlashVfx, false)
    UI.Show(Refs.DamageText, false)
    UI.ClearNotices()
    RefreshInitialHeader(self)

    PushLog("开启真实GAS与行动序轴模拟")
    battleScenario:BeginBattle()

    S.PlaybackEvents = {}
    local rawEvents = battleScenario:GetBattlePlaybackEvents()
    if rawEvents then
        local total = rawEvents:Length()
        for i = 1, total do
            table.insert(S.PlaybackEvents, rawEvents:Get(i))
        end
    end

    if #S.PlaybackEvents == 0 then
        PushLog("未生成战斗步进记录")
        return
    end

    S.PlaybackIndex = 1
    S.bPlaying = true
    S.StepTimer = 0.25
end

local function Bind(self)
    if S.bBound then return end
    S.bBound = true

    Refs = {
        HeroAvatar = UI.W(self, "Img_HeroAvatar"),
        HeroName = UI.W(self, "Txt_HeroName"),
        HeroTag = UI.W(self, "Txt_HeroTag"),
        HeroHp = UI.W(self, "Txt_HeroHp"),
        HeroPct = UI.W(self, "Txt_HeroPct"),
        HeroBar = UI.W(self, "PB_Hero"),
        HeroTrailBar = UI.W(self, "PB_HeroTrail"),
        AllyPetBadge = UI.W(self, "Panel_AllyPetBadge"),
        HeroPetAvatar = UI.W(self, "Img_HeroPetAvatar"),
        HeroPetName = UI.W(self, "Txt_HeroPetName"),

        FoeAvatar = UI.W(self, "Img_FoeAvatar"),
        FoeName = UI.W(self, "Txt_FoeName"),
        FoeTag = UI.W(self, "Txt_FoeTag"),
        FoeHp = UI.W(self, "Txt_FoeHp"),
        FoePct = UI.W(self, "Txt_FoePct"),
        FoeBar = UI.W(self, "PB_Foe"),
        FoeTrailBar = UI.W(self, "PB_FoeTrail"),
        FoePetBadge = UI.W(self, "Panel_FoePetBadge"),

        RoundText = UI.W(self, "Txt_Round"),
        RoundCapText = UI.W(self, "Txt_RoundCap"),
        StatusText = UI.W(self, "Txt_StatusNow"),
        QAlly = UI.W(self, "Panel_Q_Ally"),
        QAllyAvatar = UI.W(self, "Img_QAllyAvatar"),
        QFoe = UI.W(self, "Panel_Q_Foe"),
        QFoeAvatar = UI.W(self, "Img_QFoeAvatar"),
        QAllyPet = UI.W(self, "Panel_Q_AllyPet"),
        QFoePet = UI.W(self, "Panel_Q_FoePet"),

        SkillBannerText = UI.W(self, "Txt_SkillBanner"),
        StageHero = UI.W(self, "Img_StageHero"),
        StageAllyPet = UI.W(self, "Img_StageAllyPet"),
        StageAllyOcc = UI.W(self, "Img_StageAllyOcc"),
        StageFoe = UI.W(self, "Img_StageFoe"),
        StageFoePet = UI.W(self, "Img_StageFoePet"),
        SlashVfx = UI.W(self, "Img_SlashVfx"),
        DamageText = UI.W(self, "Txt_Damage"),

        SpeedText = UI.W(self, "Txt_Btn_Sp2"),
        PauseText = UI.W(self, "Txt_Btn_Pause"),
        TxtLogToggle = UI.W(self, "Txt_Btn_LogToggle"),

        LogPanel = UI.W(self, "LogPanel"),
        LogEmpty = UI.W(self, "Txt_LogEmpty"),
        LogLines = {},
        ResultOverlay = UI.W(self, "ResultOverlay"),
        ResultBadge = UI.W(self, "Txt_ResultBadge"),
        ResultTitle = UI.W(self, "Txt_ResultTitle"),
        ResultDetail = UI.W(self, "Txt_ResultDetail"),
    }
    for i = 0, 7 do
        Refs.LogLines[i + 1] = UI.W(self, "Txt_Log_" .. i)
    end

    local btnStart = UI.W(self, "Btn_Start")
    if btnStart then btnStart.OnClicked:Add(self, function() StartNewBattle(self) end) end
    local btnRematch = UI.W(self, "Btn_Rematch")
    if btnRematch then btnRematch.OnClicked:Add(self, function() StartNewBattle(self) end) end

    local btnResultClose = UI.W(self, "Btn_ResultClose")
    if btnResultClose then
        btnResultClose.OnClicked:Add(self, function() UI.Show(Refs.ResultOverlay, false) end)
    end

    local btnEnd = UI.W(self, "Btn_End")
    if btnEnd then
        btnEnd.OnClicked:Add(self, function()
            S.bPlaying = false
            S.bPaused = false
            ApplyTimeDilation(self)
            local battleScenario = UI.ActiveScenario(self)
            if battleScenario then
                battleScenario:FinishBattle("abort_from_hud")
            end
            PushLog("玩家主动收剑中止演武")
            ShowBattleResultModal(UE.EBattleEndReason.Aborted, UE.EBattleTeam.Invalid,
                tonumber(Refs.RoundText and Refs.RoundText:GetText() or "1") or 1, S.Setup and S.Setup.roundCap or 30)
        end)
    end

    local btnPause = UI.W(self, "Btn_Pause")
    if btnPause then
        btnPause.OnClicked:Add(self, function()
            S.bPaused = not S.bPaused
            ApplyTimeDilation(self)
            UI.SetText(Refs.StatusText, S.bPaused and "已暂停" or (S.bPlaying and "演武中" or "蓄势待发"))
        end)
    end

    local btnSpeed = UI.W(self, "Btn_Sp2")
    if btnSpeed then
        btnSpeed.OnClicked:Add(self, function()
            S.SpeedIndex = (S.SpeedIndex % #SPEED_OPTIONS) + 1
            ApplyTimeDilation(self)
        end)
    end

    local btnBackToPrep = UI.W(self, "Btn_BackToPrep")
    if btnBackToPrep then
        btnBackToPrep.OnClicked:Add(self, function()
            S.bPlaying = false
            S.bPaused = false
            S.SpeedIndex = 1
            ApplyTimeDilation(self)
            UI.RequestedMainTab = "battle"
            UI.SwitchScenario(self, "Scenario.Default")
        end)
    end

    local btnLog = UI.W(self, "Btn_LogToggle")
    if btnLog then
        btnLog.OnClicked:Add(self, function()
            SetLogPanelVisible(not S.bLogVisible)
            RefreshBattleLogs()
        end)
    end
end

function M:Construct()
    --回放全靠Tick推进, 必须在构造一开始就打开控件Tick
    UI.EnableWidgetTick(self)
    Bind(self)
    SetLogPanelVisible(false)
    ApplyTimeDilation(self)
    local cameFromPrep = (UI.PendingBattleSetup ~= nil)
    ApplyBattleSetupToScenario(self)
    UI.PendingBattleSetup = nil
    RefreshInitialHeader(self)

    -- 从演武布阵页挥剑入场时直接开战回放
    if cameFromPrep then
        StartNewBattle(self)
    end
end

function M:Tick(MyGeometry, InDeltaTime)
    if S.bPaused then return end

    local speed = SPEED_OPTIONS[S.SpeedIndex] or 1
    local scaledDt = InDeltaTime * speed

    -- 1) 角色序列帧待机循环
    S.AnimAcc = S.AnimAcc + scaledDt
    if S.AnimAcc >= 0.085 then
        S.AnimAcc = 0
        S.FrameIdx = S.FrameIdx + 1
        RefreshStageSprites(false)
    end

    -- 2) 双层毛笔残影血条缓降
    if S.TrailDelayTimer > 0 then
        S.TrailDelayTimer = S.TrailDelayTimer - InDeltaTime
    else
        local lerpFactor = math.min(1.0, InDeltaTime * 2.2)
        S.AllyTrailPct = S.AllyTrailPct + (S.AllyTargetPct - S.AllyTrailPct) * lerpFactor
        S.FoeTrailPct = S.FoeTrailPct + (S.FoeTargetPct - S.FoeTrailPct) * lerpFactor
        if Refs.HeroTrailBar then Refs.HeroTrailBar:SetPercent(S.AllyTrailPct) end
        if Refs.FoeTrailBar then Refs.FoeTrailBar:SetPercent(S.FoeTrailPct) end
    end

    -- 3) 流觞曲水行动序轴头像插值移动
    local qLerp = math.min(1.0, InDeltaTime * 8.0)
    S.QAllyVisProg = S.QAllyVisProg + (S.QAllyTargetProg - S.QAllyVisProg) * qLerp
    S.QFoeVisProg = S.QFoeVisProg + (S.QFoeTargetProg - S.QFoeVisProg) * qLerp
    UpdateQueuePositions()

    -- 4) 前冲与受击特效计时器
    if S.VfxTimer > 0 then
        S.VfxTimer = S.VfxTimer - InDeltaTime
        if S.VfxTimer <= 0 then
            UI.Show(Refs.SlashVfx, false)
        end
    end
    if S.DmgTimer > 0 then
        S.DmgTimer = S.DmgTimer - InDeltaTime
        if S.DmgTimer <= 0 then
            UI.Show(Refs.DamageText, false)
        elseif Refs.DamageText and Refs.DamageText.Slot then
            local pos = Refs.DamageText.Slot:GetPosition()
            Refs.DamageText.Slot:SetPosition(UE.FVector2D(pos.X, pos.Y - InDeltaTime * 90))
        end
    end
    if S.LungeTimer > 0 then
        S.LungeTimer = S.LungeTimer - InDeltaTime
        local wave = math.sin((math.max(0, S.LungeTimer) / 0.36) * math.pi)
        local dx = wave * 72
        if S.LungeTeam == UE.EBattleTeam.Myself then
            if Refs.StageHero then Refs.StageHero:SetRenderTranslation(UE.FVector2D(dx, 0)) end
            if Refs.StageFoe then Refs.StageFoe:SetRenderTranslation(UE.FVector2D(wave * 24, 0)) end
        else
            if Refs.StageFoe then Refs.StageFoe:SetRenderTranslation(UE.FVector2D(-dx, 0)) end
            if Refs.StageHero then Refs.StageHero:SetRenderTranslation(UE.FVector2D(-wave * 24, 0)) end
        end
        if S.LungeTimer <= 0 then
            if Refs.StageHero then Refs.StageHero:SetRenderTranslation(UE.FVector2D(0, 0)) end
            if Refs.StageFoe then Refs.StageFoe:SetRenderTranslation(UE.FVector2D(0, 0)) end
        end
    end

    -- 5) 真实C++战报步进回放计时
    if S.bPlaying then
        S.StepTimer = S.StepTimer - InDeltaTime
        if S.StepTimer <= 0 then
            local ev = S.PlaybackEvents[S.PlaybackIndex]
            if ev then
                S.PlaybackIndex = S.PlaybackIndex + 1
                TriggerStepFeedback(ev)
                S.StepTimer = 0.78 / speed
            else
                S.bPlaying = false
            end
        end
    end
end

function M:Destruct()
    local world = self and self:GetWorld() or nil
    if world then
        UE.UGameplayStatics.SetGlobalTimeDilation(world, 1.0)
        UE.UGameplayStatics.SetGamePaused(world, false)
    end
    S.bBound = false
    S.bPaused = false
    S.bPlaying = false
    S.SpeedIndex = 1
    S.PlaybackEvents = {}
    S.LastHeroFrame = ""
    S.LastPetFrame = ""
    S.LastFoeFrame = ""
    Refs = {}
end

return M
