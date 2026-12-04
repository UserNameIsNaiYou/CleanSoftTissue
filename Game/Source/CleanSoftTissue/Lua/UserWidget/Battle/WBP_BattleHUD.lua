--WBP_BattleHUD.lua - Hallmark v2.0宋院宣卷 + 顶栏三联流觞卷实战演武HUD
--职责：订阅BattlePlaybackComponent战报演出委托，驱动血条、状态、飘字、战报与暂停倍速跳过
local M = UnLua.Class()
local UI = require "common.ui"
local Data = require "common.data"

local function MakeDefaultSide(name, atk, def, maxHp, spd)
    return {
        Name = name,
        Atk = atk,
        Def = def,
        Spd = spd,
        Hp = maxHp,
        MaxHp = maxHp,
        Shield = 0,
        Energy = 0,
        MaxEnergy = 10000,
        TargetPct = 1.0,
        TrailPct = 1.0,
        States = {},
    }
end

local S = {
    bBound = false,
    bLogVisible = false,
    bPlaying = false,
    bPaused = false,

    CurrentRound = 1,
    MaxRound = 30,
    TrailDelayTimer = 0,
    DmgTimer = 0,
    PlaybackSpeed = 1,

    QAllyTargetProg = 0.88,
    QAllyVisProg = 0.88,
    QFoeTargetProg = 0.35,
    QFoeVisProg = 0.35,

    Sides = {
        ally = MakeDefaultSide("无名剑修", 2400, 860, 12000, 320),
        foe = MakeDefaultSide("敌方", 1750, 680, 10500, 260),
    },
    Setup = nil,
}
local Refs = {}

local function Clamp01(v)
    if v < 0 then return 0 end
    if v > 1 then return 1 end
    return v
end

local function SafeRemoveDelegate(delegate, obj, fn)
    if delegate and obj and fn then
        pcall(function() delegate:Remove(obj, fn) end)
    end
end

--按单位身份标签解析所属界面侧，灵宠快照不参与主角面板
local function ResolveSideKey(unitTagStr)
    if not unitTagStr or unitTagStr == "" then
        return nil
    end
    if string.find(unitTagStr, ".Pet", 1, true) then
        return nil
    end
    if string.find(unitTagStr, "Battle.Unit.Myself", 1, true) then
        return "ally"
    end
    if string.find(unitTagStr, "Battle.Unit.Enemy", 1, true) then
        return "foe"
    end
    return nil
end

--枚举比较兼容数值与枚举对象两种形态
local function IsSameEnum(left, right)
    if left == right then
        return true
    end
    local leftNumber = tonumber(left)
    local rightNumber = tonumber(right)
    return leftNumber ~= nil and rightNumber ~= nil and leftNumber == rightNumber
end

local function IsMyselfTeam(team)
    return IsSameEnum(team, UE.EBattleTeam.Myself)
end

local function CollectNameArray(nameArray)
    local result = {}
    if not nameArray then
        return result
    end
    local total = nameArray:Length()
    for i = 1, total do
        result[#result + 1] = tostring(nameArray:Get(i))
    end
    return result
end

local function HasFlag(flags, flagName)
    for _, flag in ipairs(flags) do
        if flag == flagName then
            return true
        end
    end
    return false
end

local function RefreshBattleLogs()
    local notices = UI.GetRecentNotices(8)
    local hasLines = #notices > 0
    UI.Show(Refs.LogEmpty, not hasLines)
    for i = 1, 8 do
        UI.SetText(Refs.LogLines[i], notices[i] or "")
    end
    UI.SetText(Refs.TxtLogToggle, string.format("战斗日志 (%d)", #notices))
end

local function SetLogPanelVisible(visible)
    S.bLogVisible = visible and true or false
    UI.Show(Refs.LogPanel, S.bLogVisible)
    RefreshBattleLogs()
end

local function PushLog(msg)
    UI.Notify(string.format("第%02d回合 %s", math.max(1, S.CurrentRound or 1), msg))
    RefreshBattleLogs()
end

--真实Spine舞台接管角色演绎，舞台占位控件保持隐藏
local function HideLegacyStageWidgets()
    UI.Show(Refs.BattleBg, false)
    UI.Show(Refs.ArenaGround, false)
    UI.Show(Refs.StageHero, false)
    UI.Show(Refs.StageAllyPet, false)
    UI.Show(Refs.StageAllyOcc, false)
    UI.Show(Refs.StageFoe, false)
    UI.Show(Refs.StageFoePet, false)
    UI.Show(Refs.SlashVfx, false)
end

local function UpdateQueuePositions()
    local function placePin(panel, prog)
        if not panel or not panel.Slot then return end
        local p = Clamp01(prog)
        local x = 40 + p * 682 - 33
        local y = 70 + math.sin(p * math.pi * 2.0) * 9.0
        panel.Slot:SetPosition(UE.FVector2D(x, y))
    end
    placePin(Refs.QAlly, S.QAllyVisProg)
    placePin(Refs.QFoe, S.QFoeVisProg)
end

local function RefreshSideHealth(sideKey)
    local side = S.Sides[sideKey]
    if not side then return end

    local maxHp = math.max(1, side.MaxHp or 1)
    local curHp = math.max(0, math.min(maxHp, side.Hp or 0))
    local pct = curHp / maxHp

    if pct < side.TargetPct then
        S.TrailDelayTimer = 0.24
    elseif pct > side.TrailPct then
        side.TrailPct = pct
    end
    side.TargetPct = pct

    local hpWidget = (sideKey == "ally") and Refs.HeroHp or Refs.FoeHp
    local pctWidget = (sideKey == "ally") and Refs.HeroPct or Refs.FoePct
    local barWidget = (sideKey == "ally") and Refs.HeroBar or Refs.FoeBar

    UI.SetText(hpWidget, string.format("%s / %s", UI.Group(math.floor(curHp + 0.5)), UI.Group(math.floor(maxHp + 0.5))))
    UI.SetText(pctWidget, string.format("%d%%", math.floor(pct * 100 + 0.5)))
    if barWidget then barWidget:SetPercent(pct) end
end

local function RefreshSideTagLine(sideKey)
    local side = S.Sides[sideKey]
    if not side then return end

    local maxEnergy = math.max(1, side.MaxEnergy or 10000)
    local energyPct = math.floor(Clamp01((side.Energy or 0) / maxEnergy) * 100 + 0.5)
    local text = string.format("攻 %s / 速 %s / 怒 %d%%",
        UI.Group(math.floor((side.Atk or 0) + 0.5)),
        UI.Group(math.floor((side.Spd or 0) + 0.5)),
        energyPct
    )
    local shieldVal = math.floor((side.Shield or 0) + 0.5)
    if shieldVal > 0 then
        text = text .. " / 盾 " .. UI.Group(shieldVal)
    end

    local tagWidget = (sideKey == "ally") and Refs.HeroTag or Refs.FoeTag
    UI.SetText(tagWidget, text)

    local badges = {}
    if sideKey == "ally" then
        local occCount = (S.Setup and S.Setup.myselfOccultismTags) and #S.Setup.myselfOccultismTags or 0
        if occCount > 0 then
            badges[#badges + 1] = string.format("秘术 %d 门", occCount)
        else
            badges[#badges + 1] = "无秘术"
        end
    else
        local bIsBoss = S.Setup and S.Setup.enemyEntry and S.Setup.enemyEntry.bIsBoss
        badges[#badges + 1] = bIsBoss and "[五品妖王]" or "[山海妖兽]"
    end
    if HasFlag(side.States or {}, "Battle.State.Burn") then
        badges[#badges + 1] = "[灼烧]"
    end
    if HasFlag(side.States or {}, "Battle.State.Stunned") then
        badges[#badges + 1] = "[眩晕]"
    end

    local stateWidget = (sideKey == "ally") and Refs.HeroStateBadges or Refs.FoeStateBadges
    UI.SetText(stateWidget, table.concat(badges, " "))
end

local function ShowPopupOnSide(sideKey, text)
    if not (Refs.DamageText and Refs.DamageText.Slot) then return end
    local x = (sideKey == "foe") and 1280 or 290
    Refs.DamageText.Slot:SetPosition(UE.FVector2D(x, 250))
    UI.SetText(Refs.DamageText, text)
    UI.Show(Refs.DamageText, true)
    S.DmgTimer = 0.68
end

local function FormatActionLabel(actionTagStr)
    local displayName = Data.GetTrickDisplayName(actionTagStr)
    if displayName and displayName ~= "" then
        return displayName
    end
    if string.find(actionTagStr, "Battle.Trick.Active", 1, true) then
        return "绝技"
    elseif string.find(actionTagStr, "Battle.Trick.Counter", 1, true) then
        return "反击"
    elseif string.find(actionTagStr, "Battle.Trick.Pet", 1, true) then
        return "灵宠协战"
    elseif string.find(actionTagStr, "Battle.Trick.Death", 1, true) then
        return "身陨"
    end
    return "普通剑击"
end

local function ResolveActionSeal(bMyselfAct, actionTagStr)
    if string.find(actionTagStr, "Battle.Trick.Death", 1, true) then
        return "身陨"
    elseif string.find(actionTagStr, "Battle.Trick.Pet", 1, true) then
        return "协战"
    elseif string.find(actionTagStr, "Battle.Trick.Counter", 1, true) then
        return "反击"
    elseif string.find(actionTagStr, "Battle.Trick.Active", 1, true) then
        return bMyselfAct and "绝技" or "妖诀"
    end
    return bMyselfAct and "剑击" or "敌击"
end

local function GetBattleScenario(self)
    return UI.ActiveScenario(self)
end

local function IsMatchScenario(self)
    local battleScenario = GetBattleScenario(self)
    return (battleScenario and battleScenario.IsMatchScenario and battleScenario:IsMatchScenario()) == true
end

local function GetMatchSubsystem(self)
    return UE.UCleanSoftTissueMatchSubsystem.Get(self)
end

local function GetPlayback(self)
    local battleScenario = GetBattleScenario(self)
    if not (battleScenario and battleScenario.GetBattlePlaybackComponent) then
        return nil
    end
    return battleScenario:GetBattlePlaybackComponent()
end

local function ApplyBattleSetupToScenario(self)
    Data.EnsureLoaded()
    local setup = UI.PendingBattleSetup or S.Setup or Data.BuildBattleSetup()
    S.Setup = setup

    local battleScenario = GetBattleScenario(self)
    if not battleScenario then
        return
    end
    Data.ApplyStartBattleDataToScenario(battleScenario, setup)
end

local function FindPendingUnitData(battleScenario, teamEnum, unitTagName)
    if not (battleScenario and battleScenario.GetPendingBattleUnit) then
        return nil
    end
    local ok, unitData = battleScenario:GetPendingBattleUnit(teamEnum, unitTagName)
    if ok then
        return unitData
    end
    return nil
end

--按演出状态刷新底部控制栏，暂停/继续、倍速与跳过结算并排展示
local function RefreshControlButtons()
    local playing = S.bPlaying and true or false
    UI.Show(Refs.BtnPause, playing)
    UI.Show(Refs.BtnSp2, playing)
    UI.Show(Refs.BtnEnd, playing)
    UI.Show(Refs.BtnBackToPrep, not playing)
    UI.SetText(Refs.TxtPauseBtn, S.bPaused and "继续" or "暂停")
    UI.SetText(Refs.TxtEndBtn, "跳过结算")
    UI.SetText(Refs.TxtSp2Btn, string.format("倍速 x%d", math.floor((S.PlaybackSpeed or 1) + 0.5)))
end

local function RefreshInitialHeader(self)
    local battleScenario = GetBattleScenario(self)
    local bIsMatch = IsMatchScenario(self)
    local matchSub = bIsMatch and GetMatchSubsystem(self) or nil
    local matchModel = matchSub and matchSub:GetCurrentMatch() or nil
    local buildModel = matchSub and matchSub:GetCurrentBuild() or nil

    local startData = (not bIsMatch) and battleScenario and battleScenario.GetStartBattleData and battleScenario:GetStartBattleData() or nil
    local maxRound = (startData and startData.RoundCap and startData.RoundCap > 0) and startData.RoundCap or (S.Setup and S.Setup.roundCap or 30)

    S.CurrentRound = 1
    S.MaxRound = maxRound
    UI.SetText(Refs.RoundText, "01")
    UI.SetText(Refs.RoundCapText, string.format("/ %d", maxRound))
    UI.SetText(Refs.StatusText, bIsMatch and string.format("第%d关开战", matchModel and matchModel.CurrentTurn or 1) or "蓄势待发")
    UI.SetText(Refs.BannerSeal, "待战")

    local allyName = (bIsMatch and buildModel and buildModel.HeroName ~= "" and buildModel.HeroName) or (S.Setup and S.Setup.myselfName) or "无名剑修"
    local foeName = (bIsMatch and buildModel and buildModel.NextOpponent and buildModel.NextOpponent.bValid and buildModel.NextOpponent.DisplayName ~= "" and buildModel.NextOpponent.DisplayName)
        or (S.Setup and S.Setup.enemyName) or "敌方"
    UI.SetText(Refs.SkillBannerText, string.format("%s / 蓄势待发", allyName))

    local aAtk = (bIsMatch and buildModel) and buildModel.HeroAttack or (S.Setup and S.Setup.myselfAttack or 2400)
    local aDef = (bIsMatch and buildModel) and buildModel.HeroDefense or (S.Setup and S.Setup.myselfDefense or 860)
    local aHp = (bIsMatch and buildModel) and buildModel.HeroMaxHP or (S.Setup and S.Setup.myselfMaxHp or 12000)
    local aSpd = (bIsMatch and buildModel) and buildModel.HeroSpeed or (S.Setup and S.Setup.myselfSpeed or 320)
    local fAtk = (bIsMatch and buildModel and buildModel.NextOpponent and buildModel.NextOpponent.bValid) and buildModel.NextOpponent.Attack or (S.Setup and S.Setup.enemyAttack or 1750)
    local fDef = (bIsMatch and buildModel and buildModel.NextOpponent and buildModel.NextOpponent.bValid) and buildModel.NextOpponent.Defense or (S.Setup and S.Setup.enemyDefense or 680)
    local fHp = (bIsMatch and buildModel and buildModel.NextOpponent and buildModel.NextOpponent.bValid) and buildModel.NextOpponent.MaxHP or (S.Setup and S.Setup.enemyMaxHp or 10500)
    local fSpd = (bIsMatch and buildModel and buildModel.NextOpponent and buildModel.NextOpponent.bValid) and buildModel.NextOpponent.Speed or (S.Setup and S.Setup.enemySpeed or 260)

    local aData = (not bIsMatch) and FindPendingUnitData(battleScenario, UE.EBattleTeam.Myself, "Battle.Unit.Myself.Character") or nil
    local eData = (not bIsMatch) and FindPendingUnitData(battleScenario, UE.EBattleTeam.Enemy, "Battle.Unit.Enemy.Character") or nil
    if aData then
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

    S.Sides.ally = MakeDefaultSide(allyName, aAtk, aDef, aHp, aSpd)
    S.Sides.foe = MakeDefaultSide(foeName, fAtk, fDef, fHp, fSpd)

    UI.SetText(Refs.HeroName, allyName)
    UI.SetText(Refs.FoeName, foeName)
    if Refs.HeroTrailBar then Refs.HeroTrailBar:SetPercent(1.0) end
    if Refs.FoeTrailBar then Refs.FoeTrailBar:SetPercent(1.0) end
    RefreshSideHealth("ally")
    RefreshSideHealth("foe")
    RefreshSideTagLine("ally")
    RefreshSideTagLine("foe")

    --同步头像与灵宠小标
    UI.SetAvatarPNG(Refs.HeroAvatar, Data.Hero.Portrait, "ui_ico_home")
    UI.SetAvatarPNG(Refs.QAllyAvatar, Data.Hero.Portrait, "ui_ico_home")

    local enemyIcon = (bIsMatch and buildModel and buildModel.NextOpponent and buildModel.NextOpponent.bValid and buildModel.NextOpponent.IconPath)
        or (S.Setup and S.Setup.enemyIcon or "")
    UI.SetAvatarPNG(Refs.FoeAvatar, enemyIcon, "ui_ico_battle")
    UI.SetAvatarPNG(Refs.QFoeAvatar, enemyIcon, "ui_ico_battle")

    local allyPetName = ""
    local allyPetIcon = ""
    if bIsMatch and buildModel and buildModel.bHasPet then
        allyPetName = tostring(buildModel.Pet.DisplayName or "灵宠")
        allyPetIcon = tostring(buildModel.Pet.IconPath or "")
    elseif (not bIsMatch) and S.Setup and S.Setup.myselfPetIcon and S.Setup.myselfPetIcon ~= "" then
        allyPetName = S.Setup.myselfPetName or "灵宠"
        allyPetIcon = S.Setup.myselfPetIcon
    end
    local hasAllyPet = (allyPetName ~= "")
    UI.Show(Refs.AllyPetBadge, hasAllyPet)
    if hasAllyPet then
        UI.SetAvatarPNG(Refs.HeroPetAvatar, allyPetIcon, "ui_ico_home")
        UI.SetText(Refs.HeroPetName, allyPetName)
        UI.SetText(Refs.HeroPetTag, "伴: " .. allyPetName)
    else
        UI.SetText(Refs.HeroPetTag, "独行")
    end

    local foePetName = ""
    local foePetIcon = ""
    if bIsMatch and buildModel and buildModel.NextOpponent and buildModel.NextOpponent.bValid and tostring(buildModel.NextOpponent.PetName or "") ~= "" then
        foePetName = tostring(buildModel.NextOpponent.PetName)
    elseif (not bIsMatch) and S.Setup and S.Setup.enemyPetIcon and S.Setup.enemyPetIcon ~= "" then
        foePetName = S.Setup.enemyPetName or "敌宠"
        foePetIcon = S.Setup.enemyPetIcon
    end
    local hasFoePet = (foePetName ~= "")
    UI.Show(Refs.FoePetBadge, hasFoePet)
    if hasFoePet then
        UI.SetAvatarPNG(Refs.FoePetAvatar, foePetIcon, "ui_ico_battle")
        UI.SetText(Refs.FoePetName, foePetName)
        UI.SetText(Refs.FoePetTag, "伴: " .. foePetName)
    else
        UI.SetText(Refs.FoePetTag, "独行")
    end

    UI.Show(Refs.QAllyPet, false)
    UI.Show(Refs.QFoePet, false)

    S.QAllyTargetProg = (aSpd >= fSpd) and 0.88 or 0.55
    S.QAllyVisProg = S.QAllyTargetProg
    S.QFoeTargetProg = (fSpd > aSpd) and 0.88 or 0.42
    S.QFoeVisProg = S.QFoeTargetProg
    UpdateQueuePositions()
    HideLegacyStageWidgets()
end

local function ShowBattleResultModal(self, reasonEnum, winnerEnum, endRound, maxRound)
    local badge = "完"
    local title = "演武结束"
    if IsSameEnum(reasonEnum, UE.EBattleEndReason.Success) then
        badge = "大捷"
        title = "斩妖除魔 / 大获全胜"
    elseif IsSameEnum(reasonEnum, UE.EBattleEndReason.Fail) then
        badge = "惜败"
        title = "气海受创 / 败阵而归"
    elseif IsSameEnum(reasonEnum, UE.EBattleEndReason.Timeout) then
        badge = "超时"
        title = "缠斗未决 / 回合耗尽"
    elseif IsSameEnum(reasonEnum, UE.EBattleEndReason.Aborted) then
        badge = "中止"
        title = "已中止本场战斗"
    elseif IsSameEnum(reasonEnum, UE.EBattleEndReason.Error) then
        badge = "异常"
        title = "战斗异常中断"
    end

    local detailText = string.format("第 %02d / %d 回合结算", endRound or 1, maxRound or 30)
    if IsMatchScenario(self) then
        local matchSub = GetMatchSubsystem(self)
        local m = matchSub and matchSub:GetCurrentMatch() or nil
        if m then
            local deltaText = IsSameEnum(winnerEnum, UE.EBattleTeam.Myself) and "胜场 +1" or "道心 -1"
            detailText = string.format("第 %02d 回合结算（%s）  |  胜场 %d/%d  |  道心 %d/%d",
                endRound or 1, deltaText, m.Victories or 0, m.TargetVictories or 10, m.Lives or 0, m.MaxLives or 5)
            local bWillFinish = (m.Victories >= m.TargetVictories) or (m.Lives <= 0)
            UI.SetText(Refs.TxtRematchBtn, "重播本场")
            UI.SetText(Refs.TxtResultCloseBtn, bWillFinish and "查看结算" or "下一回合")
            UI.SetText(Refs.TxtBackToPrepBtn, bWillFinish and "查看结算" or "下一回合")
        end
    else
        UI.SetText(Refs.TxtRematchBtn, "再战一场")
        UI.SetText(Refs.TxtResultCloseBtn, "关闭弹窗")
        UI.SetText(Refs.TxtBackToPrepBtn, "返回配装")
    end

    UI.SetText(Refs.ResultBadge, badge)
    UI.SetText(Refs.ResultTitle, title)
    UI.SetText(Refs.ResultDetail, detailText)
    UI.SetText(Refs.StatusText, badge)
    UI.Show(Refs.ResultOverlay, true)
end

--把权威快照写入对应界面侧
local function ApplySnapshotToSide(snapshot)
    local tagStr = tostring(snapshot.UnitTag or "")
    local sideKey = ResolveSideKey(tagStr)
    if not sideKey then return end

    local side = S.Sides[sideKey]
    local displayName = tostring(snapshot.DisplayName or "")
    if displayName ~= "" then
        side.Name = displayName
    end
    side.MaxHp = math.max(1, snapshot.MaxHP or side.MaxHp or 1)
    side.Hp = math.max(0, snapshot.HP or 0)
    side.Shield = math.max(0, snapshot.Shield or 0)
    side.Energy = math.max(0, snapshot.Energy or 0)
    side.MaxEnergy = math.max(1, snapshot.MaxEnergy or 10000)
    side.Atk = snapshot.Attack or side.Atk
    side.Def = snapshot.Defense or side.Def
    side.Spd = snapshot.Speed or side.Spd
    side.States = CollectNameArray(snapshot.States)

    UI.SetText((sideKey == "ally") and Refs.HeroName or Refs.FoeName, side.Name)
    RefreshSideHealth(sideKey)
    RefreshSideTagLine(sideKey)
end

--按表现反馈刷新飘字与战报
local function HandleSideFeedback(sideKey, feedback)
    local side = S.Sides[sideKey]
    if not side then return end

    local val = math.floor((feedback.Magnitude or 0) + 0.5)
    local flags = CollectNameArray(feedback.SourceFlags)
    local kind = feedback.Kind

    if IsSameEnum(kind, UE.EBattleReplayFeedbackKind.Damage) then
        local prefix = ""
        if HasFlag(flags, "Battle.CueFlag.Dot") then
            prefix = "灼烧 "
        elseif HasFlag(flags, "Battle.CueFlag.Pet") then
            prefix = "灵宠 "
        elseif HasFlag(flags, "Battle.CueFlag.Counter") then
            prefix = "反击 "
        elseif HasFlag(flags, "Battle.CueFlag.Combo") then
            prefix = "连击 "
        elseif HasFlag(flags, "Battle.CueFlag.Crit") then
            prefix = "暴击 "
        end
        ShowPopupOnSide(sideKey, prefix .. "-" .. UI.Group(val))
        PushLog(string.format("%s 受到 %s%s 伤害", side.Name, prefix, UI.Group(val)))
    elseif IsSameEnum(kind, UE.EBattleReplayFeedbackKind.Dodge) then
        ShowPopupOnSide(sideKey, "闪避")
        PushLog(string.format("%s 闪避了攻击", side.Name))
    elseif IsSameEnum(kind, UE.EBattleReplayFeedbackKind.Heal) then
        ShowPopupOnSide(sideKey, "+" .. UI.Group(val))
        PushLog(string.format("%s 回复 %s 生命", side.Name, UI.Group(val)))
    elseif IsSameEnum(kind, UE.EBattleReplayFeedbackKind.Shield) then
        ShowPopupOnSide(sideKey, "盾 +" .. UI.Group(val))
        PushLog(string.format("%s 获得 %s 护盾", side.Name, UI.Group(val)))
    elseif IsSameEnum(kind, UE.EBattleReplayFeedbackKind.Energy) then
        local sign = (val >= 0) and "+" or "-"
        ShowPopupOnSide(sideKey, string.format("怒 %s%s", sign, UI.Group(math.abs(val))))
        PushLog(string.format("%s 能量 %s%s", side.Name, sign, UI.Group(math.abs(val))))
    elseif IsSameEnum(kind, UE.EBattleReplayFeedbackKind.Stun) then
        ShowPopupOnSide(sideKey, "眩晕")
        PushLog(string.format("%s 被击晕", side.Name))
    elseif IsSameEnum(kind, UE.EBattleReplayFeedbackKind.StunSkipped) then
        ShowPopupOnSide(sideKey, "眩晕跳过")
        UI.SetText(Refs.StatusText, string.format("%s 被眩晕跳过", side.Name))
        PushLog(string.format("%s 陷入眩晕, 跳过本次出手", side.Name))
    elseif IsSameEnum(kind, UE.EBattleReplayFeedbackKind.Buff) then
        local stateTag = tostring(feedback.StateTag or "")
        if stateTag ~= "" then
            PushLog(string.format("%s 获得状态 %s", side.Name, stateTag))
        end
    end
end

function M:HandlePlaybackStarted()
    S.bPlaying = true
    S.bPaused = false
    UI.Show(Refs.ResultOverlay, false)
    UI.Show(Refs.DamageText, false)
    UI.ClearNotices()
    PushLog("战斗开始!")
    RefreshControlButtons()
end

function M:HandleUnitSnapshot(snapshot)
    ApplySnapshotToSide(snapshot)
end

function M:HandleRoundChanged(round, maxRound)
    S.CurrentRound = math.max(1, round or 1)
    S.MaxRound = math.max(1, maxRound or 30)
    UI.SetText(Refs.RoundText, string.format("%02d", S.CurrentRound))
    UI.SetText(Refs.RoundCapText, string.format("/ %d", S.MaxRound))
end

function M:HandleActionStarted(step)
    local bMyselfAct = IsMyselfTeam(step.ActorTeam)
    local sideKey = ResolveSideKey(tostring(step.ActorUnitTag or ""))
    local actorLabel = (step.ActorSnapshot and tostring(step.ActorSnapshot.DisplayName or "")) or ""
    if actorLabel == "" then
        actorLabel = sideKey and S.Sides[sideKey].Name or (bMyselfAct and S.Sides.ally.Name or S.Sides.foe.Name)
    end
    local skillTagStr = tostring(step.SkillTag or "")
    local stepType = tostring(step.Type or "")

    if stepType == "UnitDied" then
        UI.SetText(Refs.StatusText, string.format("%s 身陨", actorLabel))
        UI.SetText(Refs.BannerSeal, "身陨")
        UI.SetText(Refs.SkillBannerText, string.format("%s / 身陨", actorLabel))
        return
    end
    if stepType == "StunSkipped" then
        UI.SetText(Refs.StatusText, string.format("%s 被眩晕跳过", actorLabel))
        UI.SetText(Refs.BannerSeal, "眩晕")
        UI.SetText(Refs.SkillBannerText, string.format("%s / 眩晕跳过", actorLabel))
        return
    end

    local actionLabel = FormatActionLabel(skillTagStr)
    UI.SetText(Refs.StatusText, string.format("%s 出手", actorLabel))
    UI.SetText(Refs.BannerSeal, ResolveActionSeal(bMyselfAct, skillTagStr))
    UI.SetText(Refs.SkillBannerText, string.format("%s / %s", actorLabel, actionLabel))
    if bMyselfAct then
        S.QAllyTargetProg = 1.0
        S.QFoeTargetProg = 0.18
    else
        S.QFoeTargetProg = 1.0
        S.QAllyTargetProg = 0.18
    end
end

function M:HandleFeedback(feedback)
    local sideKey = ResolveSideKey(tostring(feedback.TargetUnitTag or ""))
    if not sideKey then return end
    HandleSideFeedback(sideKey, feedback)
end

function M:HandlePlaybackFinished(result)
    S.bPlaying = false
    S.bPaused = false
    ShowBattleResultModal(self, result.Reason, result.Winner, result.EndRound, result.MaxRound)
    local resultSummary = "平局"
    if IsSameEnum(result.Reason, UE.EBattleEndReason.Aborted) then
        resultSummary = "已中止"
    elseif IsSameEnum(result.Winner, UE.EBattleTeam.Myself) then
        resultSummary = "我方获胜"
    elseif IsSameEnum(result.Winner, UE.EBattleTeam.Enemy) then
        resultSummary = "敌方获胜"
    elseif IsSameEnum(result.Reason, UE.EBattleEndReason.Timeout) then
        resultSummary = "回合耗尽"
    end
    PushLog(string.format("战斗结束 (%s)", resultSummary))
    RefreshControlButtons()
end

function M:HandlePlaybackFailed(errorMessage)
    S.bPlaying = false
    S.bPaused = false
    PushLog("战报获取失败: " .. tostring(errorMessage))
    ShowBattleResultModal(self, UE.EBattleEndReason.Error, UE.EBattleTeam.Invalid, S.CurrentRound or 1, S.MaxRound or 30)
    RefreshControlButtons()
end

local function BindPlaybackEvents(self)
    local playback = GetPlayback(self)
    if not playback then return end

    playback.OnPlaybackStarted:Remove(self, self.HandlePlaybackStarted)
    playback.OnUnitSnapshot:Remove(self, self.HandleUnitSnapshot)
    playback.OnRoundChanged:Remove(self, self.HandleRoundChanged)
    playback.OnActionStarted:Remove(self, self.HandleActionStarted)
    playback.OnFeedback:Remove(self, self.HandleFeedback)
    playback.OnPlaybackFinished:Remove(self, self.HandlePlaybackFinished)
    playback.OnPlaybackFailed:Remove(self, self.HandlePlaybackFailed)

    playback.OnPlaybackStarted:Add(self, self.HandlePlaybackStarted)
    playback.OnUnitSnapshot:Add(self, self.HandleUnitSnapshot)
    playback.OnRoundChanged:Add(self, self.HandleRoundChanged)
    playback.OnActionStarted:Add(self, self.HandleActionStarted)
    playback.OnFeedback:Add(self, self.HandleFeedback)
    playback.OnPlaybackFinished:Add(self, self.HandlePlaybackFinished)
    playback.OnPlaybackFailed:Add(self, self.HandlePlaybackFailed)
end

local function UnbindPlaybackEvents(self)
    local playback = GetPlayback(self)
    if not playback then return end
    SafeRemoveDelegate(playback.OnPlaybackStarted, self, self.HandlePlaybackStarted)
    SafeRemoveDelegate(playback.OnUnitSnapshot, self, self.HandleUnitSnapshot)
    SafeRemoveDelegate(playback.OnRoundChanged, self, self.HandleRoundChanged)
    SafeRemoveDelegate(playback.OnActionStarted, self, self.HandleActionStarted)
    SafeRemoveDelegate(playback.OnFeedback, self, self.HandleFeedback)
    SafeRemoveDelegate(playback.OnPlaybackFinished, self, self.HandlePlaybackFinished)
    SafeRemoveDelegate(playback.OnPlaybackFailed, self, self.HandlePlaybackFailed)
end

--向服务端请求权威战报并开始演出
local function StartNewBattle(self)
    local battleScenario = GetBattleScenario(self)
    if not battleScenario then
        UE.UCleanSoftTissueLogLibrary.Log(2, 1, "WBP_BattleHUD::StartNewBattle no active battle scenario")
        return
    end

    S.bPlaying = false
    S.bPaused = false
    UI.Show(Refs.ResultOverlay, false)
    UI.Show(Refs.DamageText, false)
    UI.ClearNotices()
    ApplyBattleSetupToScenario(self)
    RefreshInitialHeader(self)
    BindPlaybackEvents(self)

    UI.SetText(Refs.TxtStartBtn, "重新开始")
    UI.SetText(Refs.StatusText, "战报请求中")
    RefreshControlButtons()
    battleScenario:BeginBattle()
end

local function Bind(self)
    if S.bBound then return end
    S.bBound = true

    Refs = {
        HeroAvatar = UI.W(self, "Img_HeroAvatar"),
        HeroName = UI.W(self, "Txt_HeroName"),
        HeroPetTag = UI.W(self, "Txt_HeroPetTag"),
        HeroTag = UI.W(self, "Txt_HeroTag"),
        HeroStateBadges = UI.W(self, "Txt_HeroStateBadges"),
        HeroHp = UI.W(self, "Txt_HeroHp"),
        HeroPct = UI.W(self, "Txt_HeroPct"),
        HeroBar = UI.W(self, "PB_Hero"),
        HeroTrailBar = UI.W(self, "PB_HeroTrail"),
        AllyPetBadge = UI.W(self, "Panel_AllyPetBadge"),
        HeroPetAvatar = UI.W(self, "Img_HeroPetAvatar"),
        HeroPetName = UI.W(self, "Txt_HeroPetName"),

        FoeAvatar = UI.W(self, "Img_FoeAvatar"),
        FoeName = UI.W(self, "Txt_FoeName"),
        FoePetTag = UI.W(self, "Txt_FoePetTag"),
        FoeTag = UI.W(self, "Txt_FoeTag"),
        FoeStateBadges = UI.W(self, "Txt_FoeStateBadges"),
        FoeHp = UI.W(self, "Txt_FoeHp"),
        FoePct = UI.W(self, "Txt_FoePct"),
        FoeBar = UI.W(self, "PB_Foe"),
        FoeTrailBar = UI.W(self, "PB_FoeTrail"),
        FoePetBadge = UI.W(self, "Panel_FoePetBadge"),
        FoePetAvatar = UI.W(self, "Img_FoePetAvatar"),
        FoePetName = UI.W(self, "Txt_FoePetName"),

        RoundText = UI.W(self, "Txt_Round"),
        RoundCapText = UI.W(self, "Txt_RoundCap"),
        StatusText = UI.W(self, "Txt_StatusNow"),
        QAlly = UI.W(self, "Panel_Q_Ally"),
        QAllyAvatar = UI.W(self, "Img_QAllyAvatar"),
        QFoe = UI.W(self, "Panel_Q_Foe"),
        QFoeAvatar = UI.W(self, "Img_QFoeAvatar"),
        QAllyPet = UI.W(self, "Panel_Q_AllyPet"),
        QFoePet = UI.W(self, "Panel_Q_FoePet"),

        BannerSeal = UI.W(self, "Txt_BannerSeal"),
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

        TxtStartBtn = UI.W(self, "Txt_Btn_Start"),
        TxtPauseBtn = UI.W(self, "Txt_Btn_Pause"),
        TxtSp2Btn = UI.W(self, "Txt_Btn_Sp2"),
        TxtEndBtn = UI.W(self, "Txt_Btn_End"),
        TxtRematchBtn = UI.W(self, "Txt_Btn_Rematch"),
        TxtResultCloseBtn = UI.W(self, "Txt_Btn_ResultClose"),
        TxtBackToPrepBtn = UI.W(self, "Txt_Btn_BackToPrep"),
        TxtLogToggle = UI.W(self, "Txt_Btn_LogToggle"),
        LogPanel = UI.W(self, "LogPanel"),
        LogEmpty = UI.W(self, "Txt_LogEmpty"),
        LogLines = {},
        ResultOverlay = UI.W(self, "ResultOverlay"),
        ResultBadge = UI.W(self, "Txt_ResultBadge"),
        ResultTitle = UI.W(self, "Txt_ResultTitle"),
        ResultDetail = UI.W(self, "Txt_ResultDetail"),

        BtnPause = UI.W(self, "Btn_Pause"),
        BtnSp2 = UI.W(self, "Btn_Sp2"),
        BtnEnd = UI.W(self, "Btn_End"),
        BtnBackToPrep = UI.W(self, "Btn_BackToPrep"),
    }
    for i = 0, 7 do
        Refs.LogLines[i + 1] = UI.W(self, "Txt_Log_" .. i)
    end

    local btnStart = UI.W(self, "Btn_Start")
    if btnStart then
        btnStart.OnClicked:Add(self, function()
            if IsMatchScenario(self) then
                local battleScenario = GetBattleScenario(self)
                if battleScenario and battleScenario.ReplayCurrentBattle then
                    battleScenario:ReplayCurrentBattle()
                end
                return
            end
            StartNewBattle(self)
        end)
    end
    local btnRematch = UI.W(self, "Btn_Rematch")
    if btnRematch then
        btnRematch.OnClicked:Add(self, function()
            if IsMatchScenario(self) then
                local battleScenario = GetBattleScenario(self)
                if battleScenario and battleScenario.ReplayCurrentBattle then
                    battleScenario:ReplayCurrentBattle()
                end
                return
            end
            StartNewBattle(self)
        end)
    end

    local btnResultClose = UI.W(self, "Btn_ResultClose")
    if btnResultClose then
        btnResultClose.OnClicked:Add(self, function()
            UI.Show(Refs.ResultOverlay, false)
            if IsMatchScenario(self) then
                local battleScenario = GetBattleScenario(self)
                if battleScenario and battleScenario.CompleteCurrentWatch then
                    battleScenario:CompleteCurrentWatch()
                end
            end
        end)
    end

    --暂停与继续
    if Refs.BtnPause then
        Refs.BtnPause.OnClicked:Add(self, function()
            local playback = GetPlayback(self)
            if not playback then return end
            playback:TogglePlaybackPaused()
            S.bPaused = playback:IsPlaybackPaused()
            UI.SetText(Refs.StatusText, S.bPaused and "演出暂停" or "演出继续")
            RefreshControlButtons()
        end)
    end

    --1x、2x、3x倍速循环
    if Refs.BtnSp2 then
        Refs.BtnSp2.OnClicked:Add(self, function()
            local playback = GetPlayback(self)
            if not playback then return end
            playback:CyclePlaybackSpeed()
            S.PlaybackSpeed = playback:GetPlaybackSpeed()
            PushLog(string.format("演出倍速 x%d", math.floor((S.PlaybackSpeed or 1) + 0.5)))
            RefreshControlButtons()
        end)
    end

    --跳过演出直达结算
    if Refs.BtnEnd then
        Refs.BtnEnd.OnClicked:Add(self, function()
            local playback = GetPlayback(self)
            if not playback then return end
            PushLog("跳过演出, 直达结算")
            playback:SkipToEnd()
        end)
    end

    if Refs.BtnBackToPrep then
        Refs.BtnBackToPrep.OnClicked:Add(self, function()
            S.bPlaying = false
            S.bPaused = false
            if IsMatchScenario(self) then
                local battleScenario = GetBattleScenario(self)
                if battleScenario and battleScenario.CompleteCurrentWatch then
                    battleScenario:CompleteCurrentWatch()
                end
                return
            end
            UI.RequestedMainTab = "battle"
            UI.SwitchScenario(self, "Scenario.Default")
        end)
    end

    local btnLog = UI.W(self, "Btn_LogToggle")
    if btnLog then
        btnLog.OnClicked:Add(self, function()
            SetLogPanelVisible(not S.bLogVisible)
        end)
    end

    local btnLogClose = UI.W(self, "Btn_LogClose")
    if btnLogClose then
        btnLogClose.OnClicked:Add(self, function()
            SetLogPanelVisible(false)
        end)
    end

    --跳过按钮运行时右移至倍速按钮右侧，避免与暂停按钮重叠
    if Refs.BtnEnd and Refs.BtnEnd.Slot and Refs.BtnSp2 and Refs.BtnSp2.Slot then
        local sp2Pos = Refs.BtnSp2.Slot:GetPosition()
        Refs.BtnEnd.Slot:SetPosition(UE.FVector2D(sp2Pos.X + 178.0, sp2Pos.Y))
    end

    RefreshControlButtons()
end

function M:Construct()
    UI.EnableWidgetTick(self)
    Bind(self)
    SetLogPanelVisible(false)
    HideLegacyStageWidgets()

    if IsMatchScenario(self) then
        Data.EnsureLoaded()
        BindPlaybackEvents(self)
        RefreshInitialHeader(self)
        UI.SetText(Refs.TxtStartBtn, "重播本场")
        UI.SetText(Refs.TxtBackToPrepBtn, "下一回合")
        RefreshControlButtons()
        return
    end

    local cameFromPrep = (UI.PendingBattleSetup ~= nil)
    ApplyBattleSetupToScenario(self)
    UI.PendingBattleSetup = nil
    BindPlaybackEvents(self)
    RefreshInitialHeader(self)

    if cameFromPrep then
        StartNewBattle(self)
    end
end

function M:Tick(MyGeometry, InDeltaTime)
    local allySide = S.Sides.ally
    local foeSide = S.Sides.foe

    if S.TrailDelayTimer > 0 then
        S.TrailDelayTimer = S.TrailDelayTimer - InDeltaTime
    else
        local lerpFactor = math.min(1.0, InDeltaTime * 2.2)
        allySide.TrailPct = allySide.TrailPct + (allySide.TargetPct - allySide.TrailPct) * lerpFactor
        foeSide.TrailPct = foeSide.TrailPct + (foeSide.TargetPct - foeSide.TrailPct) * lerpFactor
        if Refs.HeroTrailBar then Refs.HeroTrailBar:SetPercent(allySide.TrailPct) end
        if Refs.FoeTrailBar then Refs.FoeTrailBar:SetPercent(foeSide.TrailPct) end
    end

    local qLerp = math.min(1.0, InDeltaTime * 8.0)
    S.QAllyVisProg = S.QAllyVisProg + (S.QAllyTargetProg - S.QAllyVisProg) * qLerp
    S.QFoeVisProg = S.QFoeVisProg + (S.QFoeTargetProg - S.QFoeVisProg) * qLerp
    UpdateQueuePositions()

    if S.DmgTimer > 0 then
        S.DmgTimer = S.DmgTimer - InDeltaTime
        if S.DmgTimer <= 0 then
            UI.Show(Refs.DamageText, false)
        elseif Refs.DamageText and Refs.DamageText.Slot then
            local pos = Refs.DamageText.Slot:GetPosition()
            Refs.DamageText.Slot:SetPosition(UE.FVector2D(pos.X, pos.Y - InDeltaTime * 90))
        end
    end
end

function M:Destruct()
    UnbindPlaybackEvents(self)
    S.bBound = false
    S.bPlaying = false
    S.bPaused = false
    Refs = {}
end

return M
