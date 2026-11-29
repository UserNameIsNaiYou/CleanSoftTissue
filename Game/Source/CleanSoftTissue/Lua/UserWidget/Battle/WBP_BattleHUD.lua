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

    bPlaying = false,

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

-- 仅刷新HUD倍速与暂停按钮展示文本(流程组件不再承载倍速与暂停状态)
local function ApplyPlaybackControl(self)
    local speed = SPEED_OPTIONS[S.SpeedIndex] or 1
    UI.SetText(Refs.SpeedText, string.format("倍速 ×%d", speed))
    UI.SetText(Refs.PauseText, S.bPaused and "继续" or "暂停")
end

-- 真实Spine舞台接管角色演绎, 旧PNG舞台与全屏背景统一下沉
local function HideLegacyStageWidgets()
    UI.Show(Refs.BattleBg, false)
    UI.Show(Refs.ArenaGround, false)
    UI.Show(Refs.StageHero, false)
    UI.Show(Refs.StageAllyPet, false)
    UI.Show(Refs.StageAllyOcc, false)
    UI.Show(Refs.StageFoe, false)
    UI.Show(Refs.StageFoePet, false)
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

-- 旧PNG序列帧舞台已退役, 保留空实现以兼容历史调用点
local function RefreshStageSprites(force)
    HideLegacyStageWidgets()
end

--将PageBattlePrep传入配置或默认配置同步给ScenarioBattle
local function ApplyBattleSetupToScenario(self)
    Data.EnsureLoaded()
    local setup = UI.PendingBattleSetup or Data.BuildBattleSetup()
    S.Setup = setup

    local battleScenario = UI.ActiveScenario(self)
    if not (battleScenario and battleScenario.SetStartBattleData) then
        return
    end

    battleScenario:SetStartBattleData(Data.BuildStartBattleData(setup))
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

-- 攻击飘字与斩击表现: 只由实时命中事件驱动, 不再有回放步进
local function PlayHitPresentation(bMyselfAct, text)
    if Refs.DamageText and Refs.DamageText.Slot then
        Refs.DamageText.Slot:SetPosition(UE.FVector2D(bMyselfAct and 1280 or 290, 250))
        UI.SetText(Refs.DamageText, text)
        UI.Show(Refs.DamageText, true)
    end
    S.LungeTeam = bMyselfAct and UE.EBattleTeam.Myself or UE.EBattleTeam.Enemy
    S.LungeTimer = 0.36
    S.VfxTimer = 0.28
    S.DmgTimer = 0.68
end

-- 回合变更: 直接刷新顶栏
function M:HandleRoundChanged(round, maxRound)
    UI.SetText(Refs.RoundText, string.format("%02d", math.max(1, round or 1)))
    UI.SetText(Refs.RoundCapText, string.format("/ %d", math.max(1, maxRound or 30)))
end

-- 行动开始: 更新状态栏与行动序轴插头位置
function M:HandleActionStarted(actorTeam, actorName, actionTag)
    local bMyselfAct = (actorTeam == tonumber(UE.EBattleTeam.Myself))
    local actorLabel = tostring(actorName or "")
    if actorLabel == "" then
        actorLabel = bMyselfAct and "我方" or "敌方"
    end
    UI.SetText(Refs.StatusText, string.format("%s 出手", actorLabel))
    UI.SetText(Refs.SkillBannerText, string.format("[ %s ]", actorLabel))
    if bMyselfAct then
        S.QAllyTargetProg = 1.0
        S.QFoeTargetProg = 0.18
    else
        S.QFoeTargetProg = 1.0
        S.QAllyTargetProg = 0.18
    end
end

-- 实时战斗反馈: 血条, 护盾, 能量, 飘字与战报日志
function M:HandleFeedback(feedback)
    if not feedback or feedback.bBattleEnd then return end

    local roundNum = math.max(1, feedback.Round or 1)
    UI.SetText(Refs.RoundText, string.format("%02d", roundNum))

    RefreshHealthWidgets(feedback.MyselfHp, math.max(1, feedback.MyselfMaxHp),
        feedback.EnemyHp, math.max(1, feedback.EnemyMaxHp))

    local bMyselfAct = (feedback.ActorTeam == UE.EBattleTeam.Myself)
    local actorLabel = tostring(feedback.ActorName or "")
    if actorLabel == "" then
        actorLabel = bMyselfAct and "我方" or "敌方"
    end

    if feedback.bSkippedByStun then
        PushLog(string.format("[R%02d] %s 被眩晕, 本次行动跳过", roundNum, actorLabel))
        UI.SetText(Refs.StatusText, string.format("%s 被控", actorLabel))
        return
    end

    local dmg = math.floor((feedback.Damage or 0) + 0.5)
    local absorbed = math.floor((feedback.ShieldAbsorbed or 0) + 0.5)
    local heal = math.floor((feedback.Heal or 0) + 0.5)
    local shield = math.floor((feedback.ShieldGained or 0) + 0.5)

    if feedback.bDodged then
        PlayHitPresentation(bMyselfAct, "闪避")
        PushLog(string.format("[R%02d] %s 的攻击被闪避", roundNum, actorLabel))
    elseif dmg > 0 then
        local text = "-" .. UI.Group(dmg)
        if feedback.bCrit then
            text = "暴击 " .. text
        elseif feedback.bCombo then
            text = "连击 " .. text
        end
        PlayHitPresentation(bMyselfAct, text)
    end

    if heal > 0 then
        PushLog(string.format("[R%02d] %s 回复 %s 生命", roundNum, actorLabel, UI.Group(heal)))
    end
    if shield > 0 then
        PushLog(string.format("[R%02d] %s 获得 %s 护盾", roundNum, actorLabel, UI.Group(shield)))
    end
    if feedback.bStunned then
        PushLog(string.format("[R%02d] %s 触发击晕", roundNum, actorLabel))
    end
    if (feedback.EnergyDelta or 0) ~= 0 then
        local actorEnergy = bMyselfAct and (feedback.MyselfEnergy or 0) or (feedback.EnemyEnergy or 0)
        UI.SetText(Refs.StatusText, string.format("%s 能量 %s", actorLabel, UI.Group(math.floor(actorEnergy))))
    end
    if dmg > 0 then
        local shieldNote = absorbed > 0 and string.format(" (盾抵%s)", UI.Group(absorbed)) or ""
        PushLog(string.format("[R%02d] %s 造成 %s 伤害%s, 我血 %s / 敌血 %s",
            roundNum, actorLabel, UI.Group(dmg), shieldNote, UI.Group(feedback.MyselfHp), UI.Group(feedback.EnemyHp)))
    end
end

-- 战斗结束: 定格结果弹窗
function M:HandleResult(result)
    S.bPlaying = false
    ShowBattleResultModal(result.Reason, result.Winner, result.EndRound, result.MaxRound)
    PushLog(string.format("[终局] 第%02d回合 原因=%d 胜方=%d",
        math.max(1, result.EndRound or 1), tonumber(result.Reason) or 0, tonumber(result.Winner) or 0))
end

-- 订阅战斗流程的单一动态委托, 重复进入时先解绑
local function BindBattleEvents(self, battleScenario)
    local flow = battleScenario and battleScenario.GetBattleFlowComponent and battleScenario:GetBattleFlowComponent() or nil
    if not flow then return end
    flow.OnBattleRoundChanged:Remove(self, self.HandleRoundChanged)
    flow.OnBattleActionStarted:Remove(self, self.HandleActionStarted)
    flow.OnBattleResultReturned:Remove(self, self.HandleResult)

    flow.OnBattleRoundChanged:Add(self, self.HandleRoundChanged)
    flow.OnBattleActionStarted:Add(self, self.HandleActionStarted)
    flow.OnBattleResultReturned:Add(self, self.HandleResult)
end

-- 执行真实Spine2D实时演武, 全程由流程委托驱动表现
local function StartNewBattle(self)
    local battleScenario = UI.ActiveScenario(self)
    if not battleScenario then
        UE.UCleanSoftTissueLogLibrary.Log(2, 1, "WBP_BattleHUD::StartNewBattle no active battle scenario")
        return
    end

    S.bPaused = false
    S.bPlaying = true
    ApplyPlaybackControl(self)
    UI.Show(Refs.ResultOverlay, false)
    UI.Show(Refs.SlashVfx, false)
    UI.Show(Refs.DamageText, false)
    UI.ClearNotices()
    HideLegacyStageWidgets()
    RefreshInitialHeader(self)
    BindBattleEvents(self, battleScenario)

    PushLog("开启实时步进演算与Spine2D舞台")
    battleScenario:BeginBattle()
    UI.SetText(Refs.StatusText, "演武中")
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
        BattleBg = UI.W(self, "Img_BattleBg"),
        ArenaGround = UI.W(self, "Img_ArenaGround"),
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
            ApplyPlaybackControl(self)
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
            ApplyPlaybackControl(self)
            UI.SetText(Refs.StatusText, S.bPaused and "已暂停" or (S.bPlaying and "演武中" or "蓄势待发"))
        end)
    end

    local btnSpeed = UI.W(self, "Btn_Sp2")
    if btnSpeed then
        btnSpeed.OnClicked:Add(self, function()
            S.SpeedIndex = (S.SpeedIndex % #SPEED_OPTIONS) + 1
            ApplyPlaybackControl(self)
        end)
    end

    local btnBackToPrep = UI.W(self, "Btn_BackToPrep")
    if btnBackToPrep then
        btnBackToPrep.OnClicked:Add(self, function()
            S.bPlaying = false
            S.bPaused = false
            S.SpeedIndex = 1
            ApplyPlaybackControl(self)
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
    HideLegacyStageWidgets()
    ApplyPlaybackControl(self)
    local cameFromPrep = (UI.PendingBattleSetup ~= nil)
    ApplyBattleSetupToScenario(self)
    UI.PendingBattleSetup = nil
    BindBattleEvents(self, UI.ActiveScenario(self))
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

end

function M:Destruct()
    local battleScenario = self and UI.ActiveScenario(self) or nil
    local flow = battleScenario and battleScenario.GetBattleFlowComponent and battleScenario:GetBattleFlowComponent() or nil
    if flow then
        flow.OnBattleRoundChanged:Remove(self, self.HandleRoundChanged)
        flow.OnBattleActionStarted:Remove(self, self.HandleActionStarted)
        flow.OnBattleResultReturned:Remove(self, self.HandleResult)
    end
    S.bBound = false
    S.bPaused = false
    S.bPlaying = false
    S.SpeedIndex = 1
    S.LastHeroFrame = ""
    S.LastPetFrame = ""
    S.LastFoeFrame = ""
    Refs = {}
end

return M
