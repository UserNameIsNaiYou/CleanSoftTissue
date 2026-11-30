--WBP_BattleHUD.lua - 千里江山实战水墨演武HUD
--职责: 直接订阅BattleFlowComponent与双方主角ASC三轨GAS委托(属性/Tag/GameplayCue)驱动HUD与战报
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

local function SetLogPanelVisible(visible)
    S.bLogVisible = visible and true or false
    UI.Show(Refs.LogPanel, S.bLogVisible)
    UI.SetText(Refs.TxtLogToggle, S.bLogVisible and "笔录战报 v" or "笔录战报 ^")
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
    UI.Notify(string.format("[R%02d] %s", math.max(1, S.CurrentRound or 1), msg))
    RefreshBattleLogs()
end

--真实Spine舞台接管角色演绎, 旧PNG舞台占位控件保持隐藏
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
        local x = 40 + p * 680 - 34
        local y = 72 + math.sin(p * math.pi * 2.0) * 9.0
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
    local text = string.format("攻 %s . 速 %s . 怒 %d%%",
        UI.Group(math.floor((side.Atk or 0) + 0.5)),
        UI.Group(math.floor((side.Spd or 0) + 0.5)),
        energyPct
    )
    local shieldVal = math.floor((side.Shield or 0) + 0.5)
    if shieldVal > 0 then
        text = text .. " . 盾 " .. UI.Group(shieldVal)
    end
    if side.States.Burn then
        text = text .. " [灼烧]"
    end
    if side.States.Stunned then
        text = text .. " [眩晕]"
    end

    local tagWidget = (sideKey == "ally") and Refs.HeroTag or Refs.FoeTag
    UI.SetText(tagWidget, text)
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
    if string.find(actionTagStr, "ZhanXian", 1, true) then
        return "斩仙剑诀"
    elseif string.find(actionTagStr, "Battle.Skill.Active", 1, true) then
        return "绝技"
    elseif string.find(actionTagStr, "Battle.Action.Counter", 1, true) then
        return "反击"
    elseif string.find(actionTagStr, "Battle.Skill.Pet", 1, true) then
        return "灵宠协战"
    elseif string.find(actionTagStr, "Battle.Action.Death", 1, true) then
        return "身陨"
    end
    return "普攻"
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
    UI.SetText(Refs.SkillBannerText, "[ 蓄势待发 ]")

    local allyName = (S.Setup and S.Setup.myselfName) or "无名剑修"
    local foeName = (S.Setup and S.Setup.enemyName) or "敌方"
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

    --同步头像与灵宠小标
    UI.SetImagePNG(Refs.HeroAvatar, Data.Hero.Portrait, "ui_ico_home")
    UI.SetImagePNG(Refs.QAllyAvatar, Data.Hero.Portrait, "ui_ico_home")

    local enemyIcon = S.Setup and S.Setup.enemyIcon or ""
    UI.SetAvatarPNG(Refs.FoeAvatar, enemyIcon, "ui_ico_battle")
    UI.SetAvatarPNG(Refs.QFoeAvatar, enemyIcon, "ui_ico_battle")

    local hasAllyPet = (S.Setup and S.Setup.myselfPetIcon and S.Setup.myselfPetIcon ~= "")
    UI.Show(Refs.AllyPetBadge, hasAllyPet)
    if hasAllyPet then
        UI.SetAvatarPNG(Refs.HeroPetAvatar, S.Setup.myselfPetIcon, "ui_ico_home")
        UI.SetText(Refs.HeroPetName, S.Setup.myselfPetName or "灵宠")
    end

    local hasFoePet = (S.Setup and S.Setup.enemyPetIcon and S.Setup.enemyPetIcon ~= "")
    UI.Show(Refs.FoePetBadge, hasFoePet)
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

--解绑旧单位ASC上的三轨委托
local function UnbindUnitASCs(self)
    local allyAsc = S.Sides.ally and S.Sides.ally.Asc or nil
    if allyAsc then
        SafeRemoveDelegate(allyAsc.OnAttributeValueChanged, self, self.HandleAllyAttrChanged)
        SafeRemoveDelegate(allyAsc.OnGameplayTagChanged, self, self.HandleAllyTagChanged)
        SafeRemoveDelegate(allyAsc.OnGameplayCueExecuted, self, self.HandleAllyCueExecuted)
        S.Sides.ally.Asc = nil
    end

    local foeAsc = S.Sides.foe and S.Sides.foe.Asc or nil
    if foeAsc then
        SafeRemoveDelegate(foeAsc.OnAttributeValueChanged, self, self.HandleFoeAttrChanged)
        SafeRemoveDelegate(foeAsc.OnGameplayTagChanged, self, self.HandleFoeTagChanged)
        SafeRemoveDelegate(foeAsc.OnGameplayCueExecuted, self, self.HandleFoeCueExecuted)
        S.Sides.foe.Asc = nil
    end
end

local function BindSideUnitASC(self, sideKey, unit, onAttr, onTag, onCue)
    local side = S.Sides[sideKey]
    if not (side and unit) then return end

    local asc = unit.AbilitySystemComponent
    if not asc then return end

    side.Asc = asc
    side.States = {}

    asc.OnAttributeValueChanged:Remove(self, onAttr)
    asc.OnGameplayTagChanged:Remove(self, onTag)
    asc.OnGameplayCueExecuted:Remove(self, onCue)

    asc.OnAttributeValueChanged:Add(self, onAttr)
    asc.OnGameplayTagChanged:Add(self, onTag)
    asc.OnGameplayCueExecuted:Add(self, onCue)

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

local function HandleSideTagChanged(sideKey, tag, newCount)
    local side = S.Sides[sideKey]
    if not side then return end

    local tagStr = tostring(tag and tag.TagName or "")
    local active = (newCount or 0) > 0
    if tagStr == "Battle.State.Stunned" then
        side.States.Stunned = active
        RefreshSideTagLine(sideKey)
    elseif tagStr == "Battle.State.Burn" then
        side.States.Burn = active
        RefreshSideTagLine(sideKey)
    end
end

local function HandleSideCueExecuted(sideKey, cueTag, params)
    local side = S.Sides[sideKey]
    if not side then return end

    local cueStr = tostring(cueTag and cueTag.TagName or "")
    local val = math.floor(((params and params.RawMagnitude) or 0) + 0.5)
    local ascLib = UE.UCleanSoftTissueAbilitySystemComponent

    if cueStr == "GameplayCue.Battle.Damage" then
        local prefix = ""
        if ascLib.DoesCueHaveSourceTagByName(params, "Battle.CueFlag.Dot") then
            prefix = "灼烧 "
        elseif ascLib.DoesCueHaveSourceTagByName(params, "Battle.CueFlag.Pet") then
            prefix = "灵宠 "
        elseif ascLib.DoesCueHaveSourceTagByName(params, "Battle.CueFlag.Counter") then
            prefix = "反击 "
        elseif ascLib.DoesCueHaveSourceTagByName(params, "Battle.CueFlag.Combo") then
            prefix = "连击 "
        elseif ascLib.DoesCueHaveSourceTagByName(params, "Battle.CueFlag.Crit") then
            prefix = "暴击 "
        end
        ShowPopupOnSide(sideKey, prefix .. "-" .. UI.Group(val))
        PushLog(string.format("%s 受到 %s%s 伤害", side.Name, prefix, UI.Group(val)))
    elseif cueStr == "GameplayCue.Battle.Dodge" then
        ShowPopupOnSide(sideKey, "闪避")
        PushLog(string.format("%s 闪避了攻击", side.Name))
    elseif cueStr == "GameplayCue.Battle.Heal" then
        ShowPopupOnSide(sideKey, "+" .. UI.Group(val))
        PushLog(string.format("%s 回复 %s 生命", side.Name, UI.Group(val)))
    elseif cueStr == "GameplayCue.Battle.Shield" then
        ShowPopupOnSide(sideKey, "盾 +" .. UI.Group(val))
        PushLog(string.format("%s 获得 %s 护盾", side.Name, UI.Group(val)))
    elseif cueStr == "GameplayCue.Battle.Stun" then
        if ascLib.DoesCueHaveSourceTagByName(params, "Battle.CueFlag.StunSkipped") then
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

function M:HandleAllyTagChanged(tag, newCount)
    HandleSideTagChanged("ally", tag, newCount)
end

function M:HandleFoeTagChanged(tag, newCount)
    HandleSideTagChanged("foe", tag, newCount)
end

function M:HandleAllyCueExecuted(cueTag, params)
    HandleSideCueExecuted("ally", cueTag, params)
end

function M:HandleFoeCueExecuted(cueTag, params)
    HandleSideCueExecuted("foe", cueTag, params)
end

--开战广播: 生成单位与ASC已就绪, 在此挂载双方三轨委托并拉取初始属性快照
function M:HandleBattleStarted()
    UnbindUnitASCs(self)
    local battleScenario = UI.ActiveScenario(self)
    local flow = battleScenario and battleScenario.GetBattleFlowComponent and battleScenario:GetBattleFlowComponent() or nil
    if not flow then return end

    local allyUnit = flow:FindBattleUnit(MakeGameplayTag("Battle.Unit.Myself.Character"))
    local foeUnit = flow:FindBattleUnit(MakeGameplayTag("Battle.Unit.Enemy.Character"))
    BindSideUnitASC(self, "ally", allyUnit, self.HandleAllyAttrChanged, self.HandleAllyTagChanged, self.HandleAllyCueExecuted)
    BindSideUnitASC(self, "foe", foeUnit, self.HandleFoeAttrChanged, self.HandleFoeTagChanged, self.HandleFoeCueExecuted)
end

--回合变更: 直接刷新顶栏
function M:HandleRoundChanged(round, maxRound)
    S.CurrentRound = math.max(1, round or 1)
    S.MaxRound = math.max(1, maxRound or 30)
    UI.SetText(Refs.RoundText, string.format("%02d", S.CurrentRound))
    UI.SetText(Refs.RoundCapText, string.format("/ %d", S.MaxRound))
end

--行动开始: 更新状态栏, 招式横幅与行动序轴插头位置
function M:HandleActionStarted(actorTeam, actorName, actionTag)
    local bMyselfAct = (actorTeam == UE.EBattleTeam.Myself) or (actorTeam == tonumber(UE.EBattleTeam.Myself))
    local actorLabel = tostring(actorName or "")
    if actorLabel == "" then
        actorLabel = bMyselfAct and S.Sides.ally.Name or S.Sides.foe.Name
    end
    local actionLabel = FormatActionLabel(tostring(actionTag and actionTag.TagName or ""))
    UI.SetText(Refs.StatusText, string.format("%s . %s", actorLabel, actionLabel))
    UI.SetText(Refs.SkillBannerText, string.format("[ %s . %s ]", actorLabel, actionLabel))
    if bMyselfAct then
        S.QAllyTargetProg = 1.0
        S.QFoeTargetProg = 0.18
    else
        S.QFoeTargetProg = 1.0
        S.QAllyTargetProg = 0.18
    end
end

--战斗结束: 定格结果弹窗并释放单位ASC引用
function M:HandleResult(result)
    S.bPlaying = false
    UnbindUnitASCs(self)
    ShowBattleResultModal(result.Reason, result.Winner, result.EndRound, result.MaxRound)
    PushLog(string.format("[终局] 第%02d回合 原因=%d 胜方=%d",
        math.max(1, result.EndRound or 1), tonumber(result.Reason) or 0, tonumber(result.Winner) or 0))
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

--开启一场真实Spine2D战斗, 全程由Flow事件与ASC三轨委托驱动UI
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

    PushLog("开战: 三轨GAS实时联动演武")
    battleScenario:BeginBattle()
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
            PushLog("玩家主动收剑中止演武")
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
            RefreshBattleLogs()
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
