-- common/data.lua - 运行期读取五表(DT_Character/DT_Pet/DT_Trick/DT_Occultism)并全GameplayTag化组装战斗数据
local M = {}

local DT_CHARACTER_PATH = "/Game/Data/DT_Character.DT_Character"
local DT_PET_PATH = "/Game/Data/DT_Pet.DT_Pet"
local DT_TRICK_PATH = "/Game/Data/DT_Trick.DT_Trick"
local DT_OCCULTISM_PATH = "/Game/Data/DT_Occultism.DT_Occultism"

local bLoaded = false

M.Hero = {
    TagName = "Unit.Character.Hero.Default",
    CharacterID = 140501,
    Name = "无名剑修",
    SpineTag = "Unit.Spine.Character.Friendly",
    ArtDir = "Art/frames/players/140501",
    IdleAnim = "idle",
    IdleFrames = 20,
    Portrait = "Art/frames/players/140501/idle/0000.png",
    Attack = 2400,
    Defense = 860,
    MaxHp = 12000,
    Speed = 320,
    FinalBonus = 0,
    FinalReduction = 0,
    Crit = 1600,
    Combo = 1400,
    Dodge = 600,
    Counter = 800,
    Stun = 600,
    LifeSteal = 800,
    CritDamageBonus = 2000,
    NormalAttackTrickTag = "Battle.Trick.Normal.Default",
    ActiveTrickTag = "Battle.Trick.Active.ZhanXian",
}

M.Enemies = {}
M.Pets = {}
M.Tricks = {}
M.ActiveTricks = {}
M.Occultisms = {}

M.CharactersByTag = {}
M.EnemiesByTag = {}
M.PetsByTag = {}
M.TricksByTag = {}
M.OccultismsByTag = {}

-- 玩家当前选定出战配置(全GameplayTag主键)
M.State = {
    SelectedPetTag = "Unit.Pet.111001",
    SelectedTrickTag = "Battle.Trick.Active.ZhanXian",
    SelectedOccultismTags = {},
    SelectedEnemyTag = "Unit.Character.Monster.100001",
    SelectedEnemyPetTag = "",
    RoundCap = 30,
}

-- 从CommonLibrary读取DataTable键值对转换为Lua表
local function ReadTableRowMap(tablePath, rowName)
    local pairsArray = UE.UCleanSoftTissueCommonLibrary.GetDataTableRowPairs(tablePath, rowName)
    local fields = {}
    if not pairsArray then return fields end
    local count = pairsArray:Length()
    local idx = 1
    while idx + 1 <= count do
        local key = pairsArray:Get(idx)
        local val = pairsArray:Get(idx + 1)
        fields[key] = val
        idx = idx + 2
    end
    return fields
end

-- 解析C++导出的结构体文本(如"(Attack=1980.0,Defense=1120.0)")为Lua表
local function ParseStructFields(text)
    local fields = {}
    if not text or text == "" then return fields end
    for key, value in string.gmatch(text, "([%a_][%w_]*)%s*=%s*([%-%d%.]+)") do
        fields[key] = tonumber(value) or 0
    end
    return fields
end

-- 解析DataTable导出的FGameplayTag文本(如"(TagName=\"Battle.Trick.Normal.Default\")")
local function ExtractTagName(text)
    if not text or text == "" then return "" end
    local tag = string.match(text, 'TagName%s*=%s*"([^"]+)"')
    if tag then return tag end
    return string.match(text, "^%s*([%w_%.]+)%s*$") or ""
end

-- 解析DataTable导出的TArray<FGameplayTag>文本为Tag字符串数组
local function ExtractTagArray(text)
    local tags = {}
    if not text or text == "" then return tags end
    for tag in string.gmatch(text, 'TagName%s*=%s*"([^"]+)"') do
        tags[#tags + 1] = tag
    end
    return tags
end

-- 读取DT_Character: 拆分我方主角与敌方怪物/Boss
local function LoadCharacters()
    local rowNames = UE.UCleanSoftTissueCommonLibrary.GetDataTableRowNames(DT_CHARACTER_PATH)
    if not rowNames then return end
    local total = rowNames:Length()
    for i = 1, total do
        local rowNameObj = rowNames:Get(i)
        local rowKey = tostring(rowNameObj)
        local raw = ReadTableRowMap(DT_CHARACTER_PATH, rowNameObj)
        local attrs = ParseStructFields(raw.Attributes or "")
        local bIsHero = (raw.bIsHero == "True" or raw.bIsHero == "true")
        local bIsBoss = (raw.bIsBoss == "True" or raw.bIsBoss == "true")
        local charTag = ExtractTagName(raw.CharacterTag or "")
        if charTag == "" then charTag = rowKey end
        local id = tonumber(raw.CharacterID) or 0
        local portrait = raw.PortraitPath or ""
        if portrait == "" and id > 0 and not bIsHero then
            portrait = string.format("Art/icons/monsters/%d.png", id)
        end

        local entry = {
            RowName = rowKey,
            TagName = charTag,
            CharacterID = id,
            DisplayName = (raw.DisplayName and raw.DisplayName ~= "") and raw.DisplayName or charTag,
            bIsHero = bIsHero,
            bIsBoss = bIsBoss,
            Quality = tonumber(raw.Quality) or 1,
            SpineTag = ExtractTagName(raw.SpineTag or ""),
            PortraitPath = portrait,
            IconImage = portrait,
            PreviewImage = portrait,
            VisualScale = tonumber(raw.VisualScale) or 1.0,
            Attack = attrs.Attack or 600,
            Defense = attrs.Defense or 300,
            MaxHp = attrs.MaxHp or 10000,
            Speed = attrs.Speed or 100,
            FinalBonus = attrs.FinalBonus or 0,
            FinalReduction = attrs.FinalReduction or 0,
            Crit = attrs.Crit or 0,
            Combo = attrs.Combo or 0,
            Dodge = attrs.Dodge or 0,
            Counter = attrs.Counter or 0,
            Stun = attrs.Stun or 0,
            LifeSteal = attrs.LifeSteal or 0,
            AntiCrit = attrs.AntiCrit or 0,
            AntiCombo = attrs.AntiCombo or 0,
            AntiDodge = attrs.AntiDodge or 0,
            AntiCounter = attrs.AntiCounter or 0,
            AntiStun = attrs.AntiStun or 0,
            AntiLifeSteal = attrs.AntiLifeSteal or 0,
            CritDamageBonus = attrs.CritDamageBonus or 0,
            NormalAttackTrickTag = ExtractTagName(raw.NormalAttackTrickTag or ""),
            ActiveTrickTag = ExtractTagName(raw.ActiveTrickTag or ""),
            OccultismTags = ExtractTagArray(raw.OccultismTags or ""),
            DefaultPetTag = ExtractTagName(raw.DefaultPetTag or ""),
            HasArt = portrait ~= "",
        }
        M.CharactersByTag[charTag] = entry

        if bIsHero then
            M.Hero.TagName = charTag
            M.Hero.CharacterID = id > 0 and id or M.Hero.CharacterID
            M.Hero.Name = entry.DisplayName
            M.Hero.SpineTag = entry.SpineTag ~= "" and entry.SpineTag or M.Hero.SpineTag
            M.Hero.Portrait = portrait ~= "" and portrait or M.Hero.Portrait
            M.Hero.Attack = entry.Attack
            M.Hero.Defense = entry.Defense
            M.Hero.MaxHp = entry.MaxHp
            M.Hero.Speed = entry.Speed
            M.Hero.FinalBonus = entry.FinalBonus
            M.Hero.FinalReduction = entry.FinalReduction
            M.Hero.Crit = entry.Crit
            M.Hero.Combo = entry.Combo
            M.Hero.Dodge = entry.Dodge
            M.Hero.Counter = entry.Counter
            M.Hero.Stun = entry.Stun
            M.Hero.LifeSteal = entry.LifeSteal
            M.Hero.CritDamageBonus = entry.CritDamageBonus
            if entry.NormalAttackTrickTag ~= "" then
                M.Hero.NormalAttackTrickTag = entry.NormalAttackTrickTag
            end
            if entry.ActiveTrickTag ~= "" then
                M.Hero.ActiveTrickTag = entry.ActiveTrickTag
            end
        else
            table.insert(M.Enemies, entry)
            M.EnemiesByTag[charTag] = entry
        end
    end
    table.sort(M.Enemies, function(a, b)
        if a.bIsBoss ~= b.bIsBoss then return not a.bIsBoss end
        return a.CharacterID < b.CharacterID
    end)
end

-- 读取DT_Pet: 灵宠独立成表(全Tag主键)
local function LoadPets()
    local rowNames = UE.UCleanSoftTissueCommonLibrary.GetDataTableRowNames(DT_PET_PATH)
    if not rowNames then return end
    local total = rowNames:Length()
    for i = 1, total do
        local rowNameObj = rowNames:Get(i)
        local rowKey = tostring(rowNameObj)
        local raw = ReadTableRowMap(DT_PET_PATH, rowNameObj)
        local petTag = ExtractTagName(raw.PetTag or "")
        if petTag == "" then petTag = rowKey end
        local id = tonumber(raw.PetID) or 0
        local portrait = raw.PortraitPath or ""
        if portrait == "" and id > 0 then
            portrait = string.format("Art/icons/pets/%d.png", id)
        end

        local entry = {
            RowName = rowKey,
            TagName = petTag,
            PetID = id,
            DisplayName = (raw.DisplayName and raw.DisplayName ~= "") and raw.DisplayName or petTag,
            Quality = tonumber(raw.Quality) or 1,
            SpineTag = ExtractTagName(raw.SpineTag or ""),
            PortraitPath = portrait,
            IconImage = portrait,
            PreviewImage = portrait,
            VisualScale = tonumber(raw.VisualScale) or 1.0,
            BonusAttack = tonumber(raw.BonusAttack) or 0,
            BonusDefense = tonumber(raw.BonusDefense) or 0,
            BonusMaxHP = tonumber(raw.BonusMaxHP) or 0,
            ActiveTrickTag = ExtractTagName(raw.ActiveTrickTag or ""),
            ActionIntervalRounds = tonumber(raw.ActionIntervalRounds) or 1,
            OccultismTags = ExtractTagArray(raw.OccultismTags or ""),
            HasArt = portrait ~= "",
        }
        table.insert(M.Pets, entry)
        M.PetsByTag[petTag] = entry
    end
    table.sort(M.Pets, function(a, b) return a.PetID < b.PetID end)
end

-- 读取DT_Trick: 全部主动招式(拆分ActiveUlt供挑战页挑选)
local function LoadTricks()
    local rowNames = UE.UCleanSoftTissueCommonLibrary.GetDataTableRowNames(DT_TRICK_PATH)
    if not rowNames then return end
    local total = rowNames:Length()
    for i = 1, total do
        local rowNameObj = rowNames:Get(i)
        local rowKey = tostring(rowNameObj)
        local raw = ReadTableRowMap(DT_TRICK_PATH, rowNameObj)
        local trickTag = ExtractTagName(raw.TrickTag or "")
        if trickTag == "" then trickTag = rowKey end
        local skillId = tonumber(raw.SkillID) or 0
        local category = raw.Category or "NormalAttack"
        local multBps = tonumber(raw.DamageMultiplierBps) or 10000
        local atomicText = raw.AtomicEffects or ""
        local atomicMult = string.match(atomicText, "MultiplierBps%s*=%s*(%d+)")
        if atomicMult then
            multBps = tonumber(atomicMult) or multBps
        end

        local trick = {
            RowName = rowKey,
            TagName = trickTag,
            SkillID = skillId,
            DisplayName = (raw.DisplayName and raw.DisplayName ~= "") and raw.DisplayName or rowKey,
            Description = raw.Description or "",
            Category = category,
            IconPath = raw.IconPath or "",
            EnergyCost = tonumber(raw.EnergyCost) or 0,
            CooldownRounds = tonumber(raw.CooldownRounds) or 0,
            DamageMultiplierBps = multBps,
            LuaModulePath = raw.LuaModulePath or "",
        }
        table.insert(M.Tricks, trick)
        M.TricksByTag[trickTag] = trick
        if category == "ActiveUlt" then
            table.insert(M.ActiveTricks, trick)
        end
    end
    table.sort(M.Tricks, function(a, b) return a.SkillID < b.SkillID end)
    table.sort(M.ActiveTricks, function(a, b) return a.SkillID < b.SkillID end)
end

-- 读取DT_Occultism: 全部51个被动秘术
local function LoadOccultisms()
    local rowNames = UE.UCleanSoftTissueCommonLibrary.GetDataTableRowNames(DT_OCCULTISM_PATH)
    if not rowNames then return end
    local total = rowNames:Length()
    for i = 1, total do
        local rowNameObj = rowNames:Get(i)
        local rowKey = tostring(rowNameObj)
        local raw = ReadTableRowMap(DT_OCCULTISM_PATH, rowNameObj)
        local occTag = ExtractTagName(raw.OccultismTag or "")
        if occTag == "" then occTag = rowKey end
        local skillId = tonumber(raw.SkillID) or 0
        local icon = raw.IconPath or ""
        if icon == "" and skillId > 0 then
            icon = string.format("Art/icons/occultisms/%d.png", skillId)
        end

        local occ = {
            RowName = rowKey,
            TagName = occTag,
            SkillID = skillId,
            Quality = tonumber(raw.Quality) or 1,
            DisplayName = (raw.DisplayName and raw.DisplayName ~= "") and raw.DisplayName or rowKey,
            Description = raw.Description or "",
            TriggerTiming = raw.TriggerTiming or "OnBattleStart",
            IconPath = icon,
            MaxTriggerCount = tonumber(raw.MaxTriggerCount) or 0,
        }
        table.insert(M.Occultisms, occ)
        M.OccultismsByTag[occTag] = occ
    end
    table.sort(M.Occultisms, function(a, b) return a.SkillID < b.SkillID end)
end

-- 初始化读取真实五表DataTable配置
function M.EnsureLoaded()
    if bLoaded then return end
    bLoaded = true

    M.Enemies = {}
    M.Pets = {}
    M.Tricks = {}
    M.ActiveTricks = {}
    M.Occultisms = {}

    M.CharactersByTag = {}
    M.EnemiesByTag = {}
    M.PetsByTag = {}
    M.TricksByTag = {}
    M.OccultismsByTag = {}

    LoadCharacters()
    LoadPets()
    LoadTricks()
    LoadOccultisms()

    if not M.PetsByTag[M.State.SelectedPetTag] and #M.Pets > 0 then
        M.State.SelectedPetTag = M.Pets[1].TagName
    end
    if not M.TricksByTag[M.State.SelectedTrickTag] then
        if M.TricksByTag[M.Hero.ActiveTrickTag] then
            M.State.SelectedTrickTag = M.Hero.ActiveTrickTag
        elseif #M.ActiveTricks > 0 then
            M.State.SelectedTrickTag = M.ActiveTricks[1].TagName
        end
    end
    if not M.EnemiesByTag[M.State.SelectedEnemyTag] and #M.Enemies > 0 then
        M.State.SelectedEnemyTag = M.Enemies[1].TagName
    end
end

function M.Reload()
    bLoaded = false
    M.EnsureLoaded()
end

function M.SaveSelection()
end

function M.GetSelectedPet()
    M.EnsureLoaded()
    return M.PetsByTag[M.State.SelectedPetTag] or M.Pets[1]
end

function M.GetSelectedTrick()
    M.EnsureLoaded()
    return M.TricksByTag[M.State.SelectedTrickTag] or M.ActiveTricks[1]
end

function M.GetSelectedEnemy()
    M.EnsureLoaded()
    return M.EnemiesByTag[M.State.SelectedEnemyTag] or M.Enemies[1]
end

function M.GetSelectedEnemyPet()
    M.EnsureLoaded()
    local enemyPetTag = M.State.SelectedEnemyPetTag or ""
    if enemyPetTag == "" then
        local enemy = M.GetSelectedEnemy()
        enemyPetTag = enemy and enemy.DefaultPetTag or ""
    end
    if enemyPetTag == "" then
        return nil
    end
    return M.PetsByTag[enemyPetTag]
end

function M.IsOccultismSelected(occTag)
    return (occTag and M.State.SelectedOccultismTags[occTag]) == true
end

function M.ToggleOccultism(occTag)
    if not occTag or occTag == "" then return false end
    if M.State.SelectedOccultismTags[occTag] then
        M.State.SelectedOccultismTags[occTag] = nil
        return false
    end
    M.State.SelectedOccultismTags[occTag] = true
    return true
end

function M.GetSelectedOccultismList()
    M.EnsureLoaded()
    local list = {}
    for _, occ in ipairs(M.Occultisms) do
        if M.State.SelectedOccultismTags[occ.TagName] then
            table.insert(list, occ)
        end
    end
    return list
end

local TIMING_LABELS = {
    OnBattleStart = "开战常驻",
    OnRoundStart = "回合开始",
    OnBeforeAttack = "出手前",
    OnHit = "命中时",
    OnCrit = "暴击时",
    OnDodge = "闪避时",
    OnDamaged = "受击后",
    OnHpBelowThreshold = "半血急救",
    OnCounter = "反击时",
}

function M.GetTimingLabel(timing)
    return TIMING_LABELS[timing or ""] or (timing or "被动")
end

function M.GetPetTrickDescription(pet)
    if not pet then return "" end
    M.EnsureLoaded()
    local tr = pet.ActiveTrickTag and M.TricksByTag[pet.ActiveTrickTag] or nil
    if tr and tr.Description and tr.Description ~= "" then
        return tr.Description
    end
    return string.format("每%d回合协同主人出手", pet.ActionIntervalRounds or 1)
end

function M.GetTrickDisplayName(tagName)
    M.EnsureLoaded()
    local tr = M.TricksByTag[tagName]
    if tr then return tr.DisplayName end
    local occ = M.OccultismsByTag[tagName]
    if occ then return occ.DisplayName end
    return nil
end

function M.GetAnimatedFramePath(entry, frameIndex)
    if not entry then return "" end
    if entry.ArtDir and entry.ArtDir ~= "" and (entry.FrameCount or 0) > 0 then
        local idx = math.floor(frameIndex) % entry.FrameCount
        return string.format("%s/%s/%04d.png", entry.ArtDir, entry.AnimSubdir or "stand", idx)
    end
    return entry.IconImage or entry.PortraitPath or ""
end

function M.ComputePower(attrs)
    if not attrs then return 0 end
    local atk = attrs.Attack or 0
    local def = attrs.Defense or 0
    local hp = attrs.MaxHp or 0
    local spd = attrs.Speed or 0
    return math.floor(atk * 2.5 + def * 1.5 + hp * 0.4 + spd * 6.0 + 0.5)
end

-- 返回当前可传入ScenarioBattle的完整真实对阵输入(全Tag化)
function M.BuildBattleSetup()
    M.EnsureLoaded()
    local pet = M.GetSelectedPet()
    local trick = M.GetSelectedTrick()
    local enemy = M.GetSelectedEnemy()
    local enemyPet = M.GetSelectedEnemyPet()
    local selectedOccs = M.GetSelectedOccultismList()

    local occTags = {}
    local occNames = {}
    for _, occ in ipairs(selectedOccs) do
        table.insert(occTags, occ.TagName)
        table.insert(occNames, occ.DisplayName)
    end

    local enemyAtk = enemy and enemy.Attack or 1980
    local enemyDef = enemy and enemy.Defense or 1120
    local enemyHp = enemy and enemy.MaxHp or 11200
    local enemySpd = enemy and enemy.Speed or 210

    return {
        myselfName = M.Hero.Name,
        myselfCharSpineTag = M.Hero.SpineTag,
        myselfNormalTrickTag = M.Hero.NormalAttackTrickTag or "Battle.Trick.Normal.Default",
        myselfActiveTrickTag = trick and trick.TagName or M.Hero.ActiveTrickTag,
        myselfActiveTrickName = trick and trick.DisplayName or "斩仙剑诀",
        myselfOccultismTags = occTags,
        myselfOccultismNames = occNames,

        myselfPetTag = pet and pet.TagName or "",
        myselfPetSpineTag = pet and pet.SpineTag or "Unit.Spine.Pet",
        myselfPetName = pet and pet.DisplayName or "灵狐",
        myselfPetIcon = pet and pet.IconImage or "",
        myselfPetActiveTrickTag = pet and pet.ActiveTrickTag or "Battle.Trick.Pet.Default",
        myselfPetInterval = pet and pet.ActionIntervalRounds or 0,
        myselfPetBonusAttack = pet and pet.BonusAttack or 0,
        myselfPetBonusDefense = pet and pet.BonusDefense or 0,
        myselfPetBonusMaxHp = pet and pet.BonusMaxHP or 0,

        myselfAttack = M.Hero.Attack,
        myselfDefense = M.Hero.Defense,
        myselfMaxHp = M.Hero.MaxHp,
        myselfSpeed = M.Hero.Speed,
        myselfFinalBonus = M.Hero.FinalBonus,
        myselfFinalReduction = M.Hero.FinalReduction,
        myselfCrit = M.Hero.Crit or 0,
        myselfCombo = M.Hero.Combo or 0,
        myselfDodge = M.Hero.Dodge or 0,
        myselfCounter = M.Hero.Counter or 0,
        myselfStun = M.Hero.Stun or 0,
        myselfLifeSteal = M.Hero.LifeSteal or 0,
        myselfCritDamageBonus = M.Hero.CritDamageBonus or 0,

        enemyName = enemy and enemy.DisplayName or "黑翅狂鸟",
        enemyCharacterTag = enemy and enemy.TagName or "Unit.Character.Monster.100001",
        enemyCharSpineTag = enemy and enemy.SpineTag or "Unit.Spine.Character.Enemy",
        enemyIcon = enemy and enemy.IconImage or "",
        enemyEntry = enemy,
        enemyAttack = enemyAtk,
        enemyDefense = enemyDef,
        enemyMaxHp = enemyHp,
        enemySpeed = enemySpd,
        enemyFinalBonus = enemy and enemy.FinalBonus or 0,
        enemyFinalReduction = enemy and enemy.FinalReduction or 0,
        enemyCrit = enemy and enemy.Crit or 0,
        enemyCombo = enemy and enemy.Combo or 0,
        enemyDodge = enemy and enemy.Dodge or 0,
        enemyCounter = enemy and enemy.Counter or 0,
        enemyStun = enemy and enemy.Stun or 0,
        enemyLifeSteal = enemy and enemy.LifeSteal or 0,
        enemyAntiCrit = enemy and enemy.AntiCrit or 0,
        enemyAntiCombo = enemy and enemy.AntiCombo or 0,
        enemyAntiDodge = enemy and enemy.AntiDodge or 0,
        enemyAntiCounter = enemy and enemy.AntiCounter or 0,
        enemyAntiStun = enemy and enemy.AntiStun or 0,
        enemyAntiLifeSteal = enemy and enemy.AntiLifeSteal or 0,
        enemyNormalTrickTag = enemy and enemy.NormalAttackTrickTag or "Battle.Trick.Normal.Default",
        enemyActiveTrickTag = enemy and enemy.ActiveTrickTag or "",
        enemyOccultismTags = enemy and enemy.OccultismTags or {},

        enemyPetTag = enemyPet and enemyPet.TagName or "",
        enemyPetSpineTag = enemyPet and enemyPet.SpineTag or "",
        enemyPetName = enemyPet and enemyPet.DisplayName or "",
        enemyPetIcon = enemyPet and enemyPet.IconImage or "",
        enemyPetActiveTrickTag = enemyPet and enemyPet.ActiveTrickTag or "",
        enemyPetInterval = enemyPet and enemyPet.ActionIntervalRounds or 0,

        roundCap = M.State.RoundCap or 30,
    }
end

local function MakeGameplayTag(name)
    local tag = UE.FGameplayTag()
    if name and name ~= "" then
        tag.TagName = name
    end
    return tag
end

local function AddUniqueSkillTag(skillTags, tagName)
    if not skillTags or not tagName or tagName == "" then
        return
    end
    skillTags:Add(MakeGameplayTag(tagName))
end

-- 直接经C++接口写入ScenarioBattle的待开战输入(全Tag驱动)
function M.ApplyStartBattleDataToScenario(battleScenario, setup)
    if not (battleScenario and battleScenario.ClearPendingStartBattleData and battleScenario.SetPendingBattleUnit) then
        return false
    end
    local battleSetup = setup or M.BuildBattleSetup()
    battleScenario:ClearPendingStartBattleData(battleSetup.roundCap or 30)

    -- 1) 我方主角(含伴生灵宠基础三维加成 + 选定招式 + 任意数量选定秘术)
    local hasMyselfPet = (battleSetup.myselfPetTag and battleSetup.myselfPetTag ~= "")
    local myselfChar = UE.FBattleUnitData()
    myselfChar.UnitName = battleSetup.myselfName or ""
    myselfChar.SpineTag = MakeGameplayTag(battleSetup.myselfCharSpineTag or "Unit.Spine.Character.Friendly")
    myselfChar.VisualScale = 1.0
    myselfChar.Attributes.Attack = (battleSetup.myselfAttack or 0) + (hasMyselfPet and (battleSetup.myselfPetBonusAttack or 0) or 0)
    myselfChar.Attributes.Defense = (battleSetup.myselfDefense or 0) + (hasMyselfPet and (battleSetup.myselfPetBonusDefense or 0) or 0)
    myselfChar.Attributes.MaxHp = (battleSetup.myselfMaxHp or 0) + (hasMyselfPet and (battleSetup.myselfPetBonusMaxHp or 0) or 0)
    myselfChar.Attributes.Speed = battleSetup.myselfSpeed or 0
    myselfChar.Attributes.FinalBonus = battleSetup.myselfFinalBonus or 0
    myselfChar.Attributes.FinalReduction = battleSetup.myselfFinalReduction or 0
    myselfChar.Attributes.Crit = battleSetup.myselfCrit or 0
    myselfChar.Attributes.Combo = battleSetup.myselfCombo or 0
    myselfChar.Attributes.Dodge = battleSetup.myselfDodge or 0
    myselfChar.Attributes.Counter = battleSetup.myselfCounter or 0
    myselfChar.Attributes.Stun = battleSetup.myselfStun or 0
    myselfChar.Attributes.LifeSteal = battleSetup.myselfLifeSteal or 0
    myselfChar.Attributes.CritDamageBonus = battleSetup.myselfCritDamageBonus or 0

    AddUniqueSkillTag(myselfChar.BattleSkillTags, battleSetup.myselfNormalTrickTag or "Battle.Trick.Normal.Default")
    AddUniqueSkillTag(myselfChar.BattleSkillTags, battleSetup.myselfActiveTrickTag or "Battle.Trick.Active.ZhanXian")
    for _, occTag in ipairs(battleSetup.myselfOccultismTags or {}) do
        AddUniqueSkillTag(myselfChar.BattleSkillTags, occTag)
    end
    AddUniqueSkillTag(myselfChar.BattleSkillTags, "Battle.Trick.Counter.Default")
    AddUniqueSkillTag(myselfChar.BattleSkillTags, "Battle.Trick.Death.Default")
    battleScenario:SetPendingBattleUnit(UE.EBattleTeam.Myself, "Battle.Unit.Myself.Character", myselfChar)

    if hasMyselfPet then
        local myselfPet = UE.FBattleUnitData()
        myselfPet.UnitName = battleSetup.myselfPetName or "灵宠"
        myselfPet.SpineTag = MakeGameplayTag(battleSetup.myselfPetSpineTag or "Unit.Spine.Pet")
        myselfPet.VisualScale = 1.0
        myselfPet.Attributes.Attack = 0.0
        myselfPet.Attributes.Defense = 0.0
        myselfPet.Attributes.MaxHp = 1.0
        myselfPet.Attributes.Speed = 0.0
        local petTrickTag = battleSetup.myselfPetActiveTrickTag
        if not petTrickTag or petTrickTag == "" then
            petTrickTag = "Battle.Trick.Pet.Default"
        end
        AddUniqueSkillTag(myselfPet.BattleSkillTags, petTrickTag)
        battleScenario:SetPendingBattleUnit(UE.EBattleTeam.Myself, "Battle.Unit.Myself.Pet", myselfPet)
    end

    -- 2) 敌方主角与可选伴生灵宠
    local enemyChar = UE.FBattleUnitData()
    enemyChar.UnitName = battleSetup.enemyName or ""
    enemyChar.SpineTag = MakeGameplayTag(battleSetup.enemyCharSpineTag or "Unit.Spine.Character.Enemy")
    enemyChar.VisualScale = (battleSetup.enemyEntry and battleSetup.enemyEntry.VisualScale) or 1.0
    enemyChar.Attributes.Attack = battleSetup.enemyAttack or 0
    enemyChar.Attributes.Defense = battleSetup.enemyDefense or 0
    enemyChar.Attributes.MaxHp = battleSetup.enemyMaxHp or 0
    enemyChar.Attributes.Speed = battleSetup.enemySpeed or 0
    enemyChar.Attributes.FinalBonus = battleSetup.enemyFinalBonus or 0
    enemyChar.Attributes.FinalReduction = battleSetup.enemyFinalReduction or 0
    enemyChar.Attributes.Crit = battleSetup.enemyCrit or 0
    enemyChar.Attributes.Combo = battleSetup.enemyCombo or 0
    enemyChar.Attributes.Dodge = battleSetup.enemyDodge or 0
    enemyChar.Attributes.Counter = battleSetup.enemyCounter or 0
    enemyChar.Attributes.Stun = battleSetup.enemyStun or 0
    enemyChar.Attributes.LifeSteal = battleSetup.enemyLifeSteal or 0
    enemyChar.Attributes.AntiCrit = battleSetup.enemyAntiCrit or 0
    enemyChar.Attributes.AntiCombo = battleSetup.enemyAntiCombo or 0
    enemyChar.Attributes.AntiDodge = battleSetup.enemyAntiDodge or 0
    enemyChar.Attributes.AntiCounter = battleSetup.enemyAntiCounter or 0
    enemyChar.Attributes.AntiStun = battleSetup.enemyAntiStun or 0
    enemyChar.Attributes.AntiLifeSteal = battleSetup.enemyAntiLifeSteal or 0

    local enemyNormalTag = battleSetup.enemyNormalTrickTag
    if not enemyNormalTag or enemyNormalTag == "" then
        enemyNormalTag = "Battle.Trick.Normal.Default"
    end
    AddUniqueSkillTag(enemyChar.BattleSkillTags, enemyNormalTag)
    AddUniqueSkillTag(enemyChar.BattleSkillTags, battleSetup.enemyActiveTrickTag)
    for _, occTag in ipairs(battleSetup.enemyOccultismTags or {}) do
        AddUniqueSkillTag(enemyChar.BattleSkillTags, occTag)
    end
    AddUniqueSkillTag(enemyChar.BattleSkillTags, "Battle.Trick.Counter.Default")
    AddUniqueSkillTag(enemyChar.BattleSkillTags, "Battle.Trick.Death.Default")
    battleScenario:SetPendingBattleUnit(UE.EBattleTeam.Enemy, "Battle.Unit.Enemy.Character", enemyChar)

    if battleSetup.enemyPetTag and battleSetup.enemyPetTag ~= "" then
        local enemyPet = UE.FBattleUnitData()
        enemyPet.UnitName = battleSetup.enemyPetName or "敌方灵宠"
        enemyPet.SpineTag = MakeGameplayTag(battleSetup.enemyPetSpineTag or "Unit.Spine.Pet")
        enemyPet.VisualScale = 1.0
        enemyPet.Attributes.Attack = 0.0
        enemyPet.Attributes.Defense = 0.0
        enemyPet.Attributes.MaxHp = 1.0
        enemyPet.Attributes.Speed = 0.0
        local enemyPetTrickTag = battleSetup.enemyPetActiveTrickTag
        if not enemyPetTrickTag or enemyPetTrickTag == "" then
            enemyPetTrickTag = "Battle.Trick.Pet.Default"
        end
        AddUniqueSkillTag(enemyPet.BattleSkillTags, enemyPetTrickTag)
        battleScenario:SetPendingBattleUnit(UE.EBattleTeam.Enemy, "Battle.Unit.Enemy.Pet", enemyPet)
    end
    return true
end

return M
