-- WBP_BattleHUD.lua - Hallmark v2.0 宋院宣卷 + 顶栏三联流觞卷实战演武HUD
-- 职责: 订阅BattleFlowComponent事件, ASC属性变更委托与战斗组件表现反馈驱动HUD与战报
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
        Asc = nil,
        BattleComp = nil,
    }
end

local S = {
    bBound = false,
    bLogVisible = false,
    bPlaying = false,

    CurrentRound = 1,
    MaxRound = 30,
    TrailDelayTimer = 0,
    DmgTimer = 0,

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

local function MakeGameplayTag(name)
    local tag = UE.FGameplayTag()
    if name and name ~= "" then
        tag.TagName = name
    end
    return tag
end

local function SafeRemoveDelegate(delegate, obj, fn)
    if delegate and obj and fn then
        pcall(function() delegate:Remove(obj, fn) end)
    end
end

-- HUD状态行关心的GAS状态Tag, 仅在布尔翻转时刷新文本
local StateTags = {
    Stunned = MakeGameplayTag("Battle.State.Stunned"),
    Burn = MakeGameplayTag("Battle.State.Burn"),
}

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

-- 真实Spine舞台接管角色演绎, 旧PNG舞台占位控件保持隐藏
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
    if side.States.Burn then
        badges[#badges + 1] = "[灼烧]"
    end
    if side.States.Stunned then
        badges[#badges + 1] = "[眩晕]"
    end

    local stateWidget = (sideKey == "ally") and Refs.HeroStateBadges or Refs.FoeStateBadges
    UI.SetText(stateWidget, table.concat(badges, " "))
end

-- 按名直读ASC的Tag计数, 仅在眩晕/灼烧状态翻转时刷新状态行
local function SyncSideStateTags(sideKey)
    local side = S.Sides[sideKey]
    local asc = side and side.Asc or nil
    if not asc then return end

    local stunned = asc:GetGameplayTagCount(StateTags.Stunned) > 0
    local burn = asc:GetGameplayTagCount(StateTags.Burn) > 0
    if side.States.Stunned == stunned and side.States.Burn == burn then
        return
    end

    side.States.Stunned = stunned
    side.States.Burn = burn
    RefreshSideTagLine(sideKey)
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

local function ApplyBattleSetupToScenario(self)
    Data.EnsureLoaded()
    local setup = UI.PendingBattleSetup or S.Setup or Data.BuildBattleSetup()
    S.Setup = setup

    local battleScenario = UI.ActiveScenario(self)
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

local function RefreshInitialHeader(self)
    local battleScenario = UI.ActiveScenario(self)
    local startData = battleScenario and battleScenario.GetStartBattleData and battleScenario:GetStartBattleData() or nil
    local maxRound = (startData and startData.RoundCap and startData.RoundCap > 0) and startData.RoundCap or (S.Setup and S.Setup.roundCap or 30)

    S.CurrentRound = 1
    S.MaxRound = maxRound
    UI.SetText(Refs.RoundText, "01")
    UI.SetText(Refs.RoundCapText, string.format("/ %d", maxRound))
    UI.SetText(Refs.StatusText, "蓄势待发")
    UI.SetText(Refs.BannerSeal, "待战")

    local allyName = (S.Setup and S.Setup.myselfName) or "无名剑修"
    local foeName = (S.Setup and S.Setup.enemyName) or "敌方"
    UI.SetText(Refs.SkillBannerText, string.format("%s / 蓄势待发", allyName))

    local aAtk = S.Setup and S.Setup.myselfAttack or 2400
    local aDef = S.Setup and S.Setup.myselfDefense or 860
    local aHp = S.Setup and S.Setup.myselfMaxHp or 12000
    local aSpd = S.Setup and S.Setup.myselfSpeed or 320
    local fAtk = S.Setup and S.Setup.enemyAttack or 1750
    local fDef = S.Setup and S.Setup.enemyDefense or 680
    local fHp = S.Setup and S.Setup.enemyMaxHp or 10500
    local fSpd = S.Setup and S.Setup.enemySpeed or 260

    local aData = FindPendingUnitData(battleScenario, UE.EBattleTeam.Myself, "Battle.Unit.Myself.Character")
    local eData = FindPendingUnitData(battleScenario, UE.EBattleTeam.Enemy, "Battle.Unit.Enemy.Character")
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

    -- 同步头像与灵宠小标
    UI.SetAvatarPNG(Refs.HeroAvatar, Data.Hero.Portrait, "ui_ico_home")
    UI.SetAvatarPNG(Refs.QAllyAvatar, Data.Hero.Portrait, "ui_ico_home")

    local enemyIcon = S.Setup and S.Setup.enemyIcon or ""
    UI.SetAvatarPNG(Refs.FoeAvatar, enemyIcon, "ui_ico_battle")
    UI.SetAvatarPNG(Refs.QFoeAvatar, enemyIcon, "ui_ico_battle")

    local hasAllyPet = (S.Setup and S.Setup.myselfPetIcon and S.Setup.myselfPetIcon ~= "")
    UI.Show(Refs.AllyPetBadge, hasAllyPet)
    if hasAllyPet then
        UI.SetAvatarPNG(Refs.HeroPetAvatar, S.Setup.myselfPetIcon, "ui_ico_home")
        UI.SetText(Refs.HeroPetName, S.Setup.myselfPetName or "灵宠")
        UI.SetText(Refs.HeroPetTag, "伴: " .. (S.Setup.myselfPetName or "灵宠"))
    else
        UI.SetText(Refs.HeroPetTag, "独行")
    end

    local hasFoePet = (S.Setup and S.Setup.enemyPetIcon and S.Setup.enemyPetIcon ~= "")
    UI.Show(Refs.FoePetBadge, hasFoePet)
    if hasFoePet then
        UI.SetAvatarPNG(Refs.FoePetAvatar, S.Setup.enemyPetIcon, "ui_ico_battle")
        UI.SetText(Refs.FoePetName, S.Setup.enemyPetName or "敌宠")
        UI.SetText(Refs.FoePetTag, "伴: " .. (S.Setup.enemyPetName or "敌宠"))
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

local function ShowBattleResultModal(reasonEnum, winnerEnum, endRound, maxRound)
    local badge = "完"
    local title = "演武结束"
    if reasonEnum == UE.EBattleEndReason.Success then
        badge = "大捷"
        title = "斩妖除魔 / 大获全胜"
    elseif reasonEnum == UE.EBattleEndReason.Fail then
        badge = "惜败"
        title = "气海受创 / 败阵而归"
    elseif reasonEnum == UE.EBattleEndReason.Timeout then
        badge = "超时"
        title = "缠斗未决 / 回合耗尽"
    elseif reasonEnum == UE.EBattleEndReason.Aborted then
        badge = "中止"
        title = "已中止本场战斗"
    elseif reasonEnum == UE.EBattleEndReason.Error then
        badge = "异常"
        title = "战斗异常中断"
    end

    UI.SetText(Refs.ResultBadge, badge)
    UI.SetText(Refs.ResultTitle, title)
    UI.SetText(Refs.ResultDetail, string.format("第 %02d / %d 回合结算", endRound or 1, maxRound or 30))
    UI.SetText(Refs.StatusText, badge)
    UI.Show(Refs.ResultOverlay, true)
end

-- 解绑旧单位ASC与战斗组件上的表现委托
local function UnbindUnitASCs(self)
    local allySide = S.Sides.ally
    if allySide then
        if allySide.Asc then
            SafeRemoveDelegate(allySide.Asc.OnAttributeValueChanged, self, self.HandleAllyAttrChanged)
            allySide.Asc = nil
        end
        if allySide.BattleComp then
            SafeRemoveDelegate(allySide.BattleComp.OnBattleFeedback, self, self.HandleAllyBattleFeedback)
            allySide.BattleComp = nil
        end
    end

    local foeSide = S.Sides.foe
    if foeSide then
        if foeSide.Asc then
            SafeRemoveDelegate(foeSide.Asc.OnAttributeValueChanged, self, self.HandleFoeAttrChanged)
            foeSide.Asc = nil
        end
        if foeSide.BattleComp then
            SafeRemoveDelegate(foeSide.BattleComp.OnBattleFeedback, self, self.HandleFoeBattleFeedback)
            foeSide.BattleComp = nil
        end
    end
end

local function BindSideUnitASC(self, sideKey, unit, onAttr, onFeedback)
    local side = S.Sides[sideKey]
    if not (side and unit) then return end

    local asc = unit.AbilitySystemComponent
    if not asc then return end

    side.Asc = asc
    side.States = {}

    asc.OnAttributeValueChanged:Remove(self, onAttr)
    asc.OnAttributeValueChanged:Add(self, onAttr)

    for _, attrName in ipairs({ "MaxHP", "HP", "Shield", "Energy", "MaxEnergy" }) do
        asc:WatchAttributeByName(attrName)
    end

    local battleComp = UE.UCleanSoftTissueBattleComponent.FindBattleComponent(unit)
    side.BattleComp = battleComp
    if battleComp then
        battleComp.OnBattleFeedback:Remove(self, onFeedback)
        battleComp.OnBattleFeedback:Add(self, onFeedback)
    end

    side.MaxHp = math.max(1, asc:GetNumericAttributeByName("MaxHP"))
    side.Hp = asc:GetNumericAttributeByName("HP")
    side.Shield = asc:GetNumericAttributeByName("Shield")
    side.Energy = asc:GetNumericAttributeByName("Energy")
    side.MaxEnergy = math.max(1, asc:GetNumericAttributeByName("MaxEnergy"))
    side.Atk = asc:GetNumericAttributeByName("Attack")
    side.Spd = asc:GetNumericAttributeByName("Speed")

    side.TargetPct = Clamp01(side.Hp / side.MaxHp)
    side.TrailPct = side.TargetPct
    local trailBar = (sideKey == "ally") and Refs.HeroTrailBar or Refs.FoeTrailBar
    if trailBar then trailBar:SetPercent(side.TrailPct) end
    RefreshSideHealth(sideKey)
    SyncSideStateTags(sideKey)
    RefreshSideTagLine(sideKey)
end

local function HandleSideAttrChanged(sideKey, attrName, newVal, oldVal)
    local side = S.Sides[sideKey]
    if not side then return end

    local key = tostring(attrName or "")
    if key == "HP" then
        side.Hp = newVal or 0
        RefreshSideHealth(sideKey)
    elseif key == "MaxHP" then
        side.MaxHp = math.max(1, newVal or 1)
        RefreshSideHealth(sideKey)
    elseif key == "Shield" then
        side.Shield = math.max(0, newVal or 0)
        RefreshSideTagLine(sideKey)
    elseif key == "Energy" then
        side.Energy = math.max(0, newVal or 0)
        RefreshSideTagLine(sideKey)
    elseif key == "MaxEnergy" then
        side.MaxEnergy = math.max(1, newVal or 1)
        RefreshSideTagLine(sideKey)
    end
end

local function HandleSideBattleFeedback(sideKey, feedbackTag, magnitude, sourceFlags)
    local side = S.Sides[sideKey]
    if not side then return end

    local tagStr = tostring(feedbackTag and feedbackTag.TagName or "")
    local val = math.floor((magnitude or 0) + 0.5)
    local battleLib = UE.UCleanSoftTissueBattleComponent

    if tagStr == "GameplayCue.Battle.Damage" then
        local prefix = ""
        if battleLib.DoesFeedbackHaveFlagByName(sourceFlags, "Battle.CueFlag.Dot") then
            prefix = "灼烧 "
        elseif battleLib.DoesFeedbackHaveFlagByName(sourceFlags, "Battle.CueFlag.Pet") then
            prefix = "灵宠 "
        elseif battleLib.DoesFeedbackHaveFlagByName(sourceFlags, "Battle.CueFlag.Counter") then
            prefix = "反击 "
        elseif battleLib.DoesFeedbackHaveFlagByName(sourceFlags, "Battle.CueFlag.Combo") then
            prefix = "连击 "
        elseif battleLib.DoesFeedbackHaveFlagByName(sourceFlags, "Battle.CueFlag.Crit") then
            prefix = "暴击 "
        end
        ShowPopupOnSide(sideKey, prefix .. "-" .. UI.Group(val))
        PushLog(string.format("%s 受到 %s%s 伤害", side.Name, prefix, UI.Group(val)))
    elseif tagStr == "GameplayCue.Battle.Dodge" then
        ShowPopupOnSide(sideKey, "闪避")
        PushLog(string.format("%s 闪避了攻击", side.Name))
    elseif tagStr == "GameplayCue.Battle.Heal" then
        ShowPopupOnSide(sideKey, "+" .. UI.Group(val))
        PushLog(string.format("%s 回复 %s 生命", side.Name, UI.Group(val)))
    elseif tagStr == "GameplayCue.Battle.Shield" then
        ShowPopupOnSide(sideKey, "盾 +" .. UI.Group(val))
        PushLog(string.format("%s 获得 %s 护盾", side.Name, UI.Group(val)))
    elseif tagStr == "GameplayCue.Battle.Stun" then
        if battleLib.DoesFeedbackHaveFlagByName(sourceFlags, "Battle.CueFlag.StunSkipped") then
            ShowPopupOnSide(sideKey, "眩晕跳过")
            UI.SetText(Refs.StatusText, string.format("%s 被眩晕跳过", side.Name))
            PushLog(string.format("%s 陷入眩晕, 跳过本次出手", side.Name))
        else
            ShowPopupOnSide(sideKey, "眩晕")
            PushLog(string.format("%s 被击晕", side.Name))
        end
    end
end

function M:HandleAllyAttrChanged(attrName, newVal, oldVal)
    HandleSideAttrChanged("ally", attrName, newVal, oldVal)
end

function M:HandleFoeAttrChanged(attrName, newVal, oldVal)
    HandleSideAttrChanged("foe", attrName, newVal, oldVal)
end

function M:HandleAllyBattleFeedback(feedbackTag, magnitude, sourceFlags)
    HandleSideBattleFeedback("ally", feedbackTag, magnitude, sourceFlags)
end

function M:HandleFoeBattleFeedback(feedbackTag, magnitude, sourceFlags)
    HandleSideBattleFeedback("foe", feedbackTag, magnitude, sourceFlags)
end

-- 开战广播: 生成单位与ASC已就绪, 在此挂载双方属性委托与战斗表现反馈并拉取初始属性快照
function M:HandleBattleStarted()
    UnbindUnitASCs(self)
    local battleScenario = UI.ActiveScenario(self)
    local flow = battleScenario and battleScenario.GetBattleFlowComponent and battleScenario:GetBattleFlowComponent() or nil
    if not flow then return end

    local allyUnit = flow:FindBattleUnit(MakeGameplayTag("Battle.Unit.Myself.Character"))
    local foeUnit = flow:FindBattleUnit(MakeGameplayTag("Battle.Unit.Enemy.Character"))
    BindSideUnitASC(self, "ally", allyUnit, self.HandleAllyAttrChanged, self.HandleAllyBattleFeedback)
    BindSideUnitASC(self, "foe", foeUnit, self.HandleFoeAttrChanged, self.HandleFoeBattleFeedback)
end

-- 回合变更: 直接刷新顶栏
function M:HandleRoundChanged(round, maxRound)
    S.CurrentRound = math.max(1, round or 1)
    S.MaxRound = math.max(1, maxRound or 30)
    UI.SetText(Refs.RoundText, string.format("%02d", S.CurrentRound))
    UI.SetText(Refs.RoundCapText, string.format("/ %d", S.MaxRound))
end

-- 行动开始: 更新状态栏, 招式横幅与行动序轴插头位置
function M:HandleActionStarted(actorTeam, actorName, actionTag)
    local bMyselfAct = (actorTeam == UE.EBattleTeam.Myself) or (actorTeam == tonumber(UE.EBattleTeam.Myself))
    local actorLabel = tostring(actorName or "")
    if actorLabel == "" then
        actorLabel = bMyselfAct and S.Sides.ally.Name or S.Sides.foe.Name
    end
    local actionTagStr = tostring(actionTag and actionTag.TagName or "")
    local actionLabel = FormatActionLabel(actionTagStr)
    UI.SetText(Refs.StatusText, string.format("%s 出手", actorLabel))
    UI.SetText(Refs.BannerSeal, ResolveActionSeal(bMyselfAct, actionTagStr))
    UI.SetText(Refs.SkillBannerText, string.format("%s / %s", actorLabel, actionLabel))
    if bMyselfAct then
        S.QAllyTargetProg = 1.0
        S.QFoeTargetProg = 0.18
    else
        S.QFoeTargetProg = 1.0
        S.QAllyTargetProg = 0.18
    end
end

-- 战斗结束: 定格结果弹窗并释放单位ASC引用
function M:HandleResult(result)
    S.bPlaying = false
    UnbindUnitASCs(self)
    ShowBattleResultModal(result.Reason, result.Winner, result.EndRound, result.MaxRound)
    local resultSummary = "平局"
    if result.Reason == UE.EBattleEndReason.Aborted then
        resultSummary = "已中止"
    elseif result.Winner == UE.EBattleTeam.Myself then
        resultSummary = "我方获胜"
    elseif result.Winner == UE.EBattleTeam.Enemy then
        resultSummary = "敌方获胜"
    elseif result.Reason == UE.EBattleEndReason.Timeout then
        resultSummary = "回合耗尽"
    end
    PushLog(string.format("第%02d回合 战斗结束 (%s)", math.max(1, result.EndRound or 1), resultSummary))
end

local function BindBattleEvents(self, battleScenario)
    local flow = battleScenario and battleScenario.GetBattleFlowComponent and battleScenario:GetBattleFlowComponent() or nil
    if not flow then return end
    flow.OnBattleStarted:Remove(self, self.HandleBattleStarted)
    flow.OnBattleRoundChanged:Remove(self, self.HandleRoundChanged)
    flow.OnBattleActionStarted:Remove(self, self.HandleActionStarted)
    flow.OnBattleResultReturned:Remove(self, self.HandleResult)

    flow.OnBattleStarted:Add(self, self.HandleBattleStarted)
    flow.OnBattleRoundChanged:Add(self, self.HandleRoundChanged)
    flow.OnBattleActionStarted:Add(self, self.HandleActionStarted)
    flow.OnBattleResultReturned:Add(self, self.HandleResult)
end

-- 开启一场真实Spine2D战斗, 由Flow事件, ASC属性委托与战斗组件表现反馈驱动UI
local function StartNewBattle(self)
    local battleScenario = UI.ActiveScenario(self)
    if not battleScenario then
        UE.UCleanSoftTissueLogLibrary.Log(2, 1, "WBP_BattleHUD::StartNewBattle no active battle scenario")
        return
    end

    UnbindUnitASCs(self)
    S.bPlaying = true
    UI.Show(Refs.ResultOverlay, false)
    UI.Show(Refs.DamageText, false)
    UI.ClearNotices()
    ApplyBattleSetupToScenario(self)
    RefreshInitialHeader(self)
    BindBattleEvents(self, battleScenario)

    UI.SetText(Refs.TxtStartBtn, "重新开始")
    PushLog("战斗开始!")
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
            UnbindUnitASCs(self)
            local battleScenario = UI.ActiveScenario(self)
            if battleScenario then
                battleScenario:FinishBattle("abort_from_hud")
            end
            PushLog("已中止当前战斗")
            ShowBattleResultModal(UE.EBattleEndReason.Aborted, UE.EBattleTeam.Invalid, S.CurrentRound or 1, S.MaxRound or 30)
        end)
    end

    UI.Show(UI.W(self, "Btn_Pause"), false)
    UI.Show(UI.W(self, "Btn_Sp2"), false)

    local btnBackToPrep = UI.W(self, "Btn_BackToPrep")
    if btnBackToPrep then
        btnBackToPrep.OnClicked:Add(self, function()
            S.bPlaying = false
            UnbindUnitASCs(self)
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
end

function M:Construct()
    UI.EnableWidgetTick(self)
    Bind(self)
    SetLogPanelVisible(false)
    HideLegacyStageWidgets()
    local cameFromPrep = (UI.PendingBattleSetup ~= nil)
    ApplyBattleSetupToScenario(self)
    UI.PendingBattleSetup = nil
    BindBattleEvents(self, UI.ActiveScenario(self))
    RefreshInitialHeader(self)

    if cameFromPrep then
        StartNewBattle(self)
    end
end

function M:Tick(MyGeometry, InDeltaTime)
    local allySide = S.Sides.ally
    local foeSide = S.Sides.foe

    if S.bPlaying then
        SyncSideStateTags("ally")
        SyncSideStateTags("foe")
    end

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
    UnbindUnitASCs(self)
    local battleScenario = self and UI.ActiveScenario(self) or nil
    local flow = battleScenario and battleScenario.GetBattleFlowComponent and battleScenario:GetBattleFlowComponent() or nil
    if flow then
        SafeRemoveDelegate(flow.OnBattleStarted, self, self.HandleBattleStarted)
        SafeRemoveDelegate(flow.OnBattleRoundChanged, self, self.HandleRoundChanged)
        SafeRemoveDelegate(flow.OnBattleActionStarted, self, self.HandleActionStarted)
        SafeRemoveDelegate(flow.OnBattleResultReturned, self, self.HandleResult)
    end
    S.bBound = false
    S.bPlaying = false
    Refs = {}
end

return M
