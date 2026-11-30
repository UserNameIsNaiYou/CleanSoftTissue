-- common/data.lua - 运行期读取正交三表(DT_Monster/DT_Pet/DT_Skill)并维护真实布阵传参态
local M = {}

local DT_MONSTER_PATH = "/Game/Data/DT_Monster.DT_Monster"
local DT_PET_PATH = "/Game/Data/DT_Pet.DT_Pet"
local DT_SKILL_PATH = "/Game/Data/DT_Skill.DT_Skill"

local bLoaded = false

-- 游戏实际已有主角基础战斗属性(对齐ScenarioBattle默认口径)
M.Hero = {
    MonsterID = 140501,
    Name = "无名剑修",
    CharacterTag = "Unit.Spine.Character.Friendly",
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
    ActiveSkillTag = "Battle.Skill.Active.ZhanXian",
}

M.Monsters = {}
M.Pets = {}
M.Occultisms = {}
M.Skills = {}
M.MonstersByID = {}
M.PetsByID = {}
M.SkillsByID = {}

-- 玩家当前选定出战配置
M.State = {
    SelectedPetID = 111001,
    SelectedEnemyID = 100001,
    SelectedEnemyPetID = 0,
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

-- 解析ExtraAnims里的额外待机动作帧数(如"idle=20,idle1=30"), 旧表迁移期兼容
local function ParseExtraAnimCount(extraStr, targetAnim)
    if not extraStr or extraStr == "" then return 0 end
    for pair in string.gmatch(extraStr, "([^,]+)") do
        local k, v = string.match(pair, "^%s*([^=]+)%s*=%s*(%d+)%s*$")
        if k == targetAnim then
            return tonumber(v) or 0
        end
    end
    return 0
end

-- 解析DataTable导出的FGameplayTag文本(如"(TagName=\"Battle.Skill.Normal.Default\")")
local function ExtractTagName(text)
    if not text or text == "" then return "" end
    local tag = string.match(text, 'TagName%s*=%s*"([^"]+)"')
    if tag then return tag end
    return string.match(text, "^%s*([%w_%.]+)%s*$") or ""
end

-- 解析DataTable导出的TArray<FGameplayTag>文本为逗号分隔列表
local function ExtractTagListText(text)
    if not text or text == "" then return "" end
    local tags = {}
    for tag in string.gmatch(text, 'TagName%s*=%s*"([^"]+)"') do
        table.insert(tags, tag)
    end
    return table.concat(tags, ",")
end

-- 兼容旧spirits目录命名并映射到Content/Art实际occultisms目录
local function NormalizeArtPath(p)
    if not p or p == "" then return "" end
    p = string.gsub(p, "^Art/icons/spirits/", "Art/icons/occultisms/")
    p = string.gsub(p, "^Art/frames/spirits/", "Art/frames/occultisms/")
    return p
end

-- 统一生成用于UI展示的条目字段, 保证各页面无需关心数据来源是哪张表
local function MakeDisplayEntry(fields)
    local portrait = NormalizeArtPath(fields.PortraitPath or "")
    if portrait == "" and (fields.ID or 0) > 0 then
        portrait = string.format(fields.IconTemplate, fields.ID)
    end
    return {
        RowName = fields.RowName,
        MonsterID = fields.ID,
        DisplayName = fields.DisplayName,
        Category = fields.Category,
        SpineTag = fields.SpineTag or "",
        PortraitPath = portrait,
        ArtDir = NormalizeArtPath(fields.ArtDir or ""),
        AnimSubdir = fields.AnimSubdir or "stand",
        FrameCount = fields.FrameCount or 0,
        AttackFrames = 0,
        PreviewImage = (fields.PreviewFrame or "") ~= "" and fields.PreviewFrame or portrait,
        IconImage = portrait,
        Attack = fields.Attack or 0,
        Defense = fields.Defense or 0,
        MaxHp = fields.MaxHp or 0,
        Speed = fields.Speed or 0,
        FinalBonus = fields.FinalBonus or 0,
        FinalReduction = fields.FinalReduction or 0,
        NormalAttackSkillID = fields.NormalAttackSkillID or 0,
        ActiveSkillID = fields.ActiveSkillID or 0,
        PassiveSkillIDs = fields.PassiveSkillIDs or "",
        NormalAttackSkillTag = fields.NormalAttackSkillTag or "",
        ActiveSkillTag = fields.ActiveSkillTag or "",
        PassiveSkillTags = fields.PassiveSkillTags or "",
        Crit = fields.Crit or 0,
        Combo = fields.Combo or 0,
        Dodge = fields.Dodge or 0,
        Counter = fields.Counter or 0,
        Stun = fields.Stun or 0,
        LifeSteal = fields.LifeSteal or 0,
        AntiCrit = fields.AntiCrit or 0,
        AntiCombo = fields.AntiCombo or 0,
        AntiDodge = fields.AntiDodge or 0,
        AntiCounter = fields.AntiCounter or 0,
        AntiStun = fields.AntiStun or 0,
        AntiLifeSteal = fields.AntiLifeSteal or 0,
        DefaultPetID = fields.DefaultPetID or 0,
        PetActiveSkillID = fields.PetActiveSkillID or 0,
        PetActionIntervalRounds = fields.PetActionIntervalRounds or 0,
        BonusAttack = fields.BonusAttack or 0,
        BonusDefense = fields.BonusDefense or 0,
        BonusMaxHP = fields.BonusMaxHP or 0,
        HasArt = portrait ~= "",
    }
end

local function SortPreferArt(a, b)
    if a.HasArt ~= b.HasArt then
        return a.HasArt
    end
    return a.MonsterID < b.MonsterID
end

--演示期只保留内存临时布阵态, 不读盘也不落盘持久化存档
local function LoadPersistedSelection()
end

function M.SaveSelection()
end

-- 读取DT_Monster: 只产出怪物与Boss
local function LoadMonsters()
    local rowNames = UE.UCleanSoftTissueCommonLibrary.GetDataTableRowNames(DT_MONSTER_PATH)
    if not rowNames then return end
    local total = rowNames:Length()
    for i = 1, total do
        local rowName = rowNames:Get(i)
        local raw = ReadTableRowMap(DT_MONSTER_PATH, rowName)
        local id = tonumber(raw.MonsterID) or 0
        local attrs = ParseStructFields(raw.Attributes or "")
        local entry = MakeDisplayEntry({
            RowName = tostring(rowName),
            ID = id,
            DisplayName = (raw.DisplayName and raw.DisplayName ~= "") and raw.DisplayName or ("#" .. tostring(id)),
            Category = (raw.bIsBoss == "True" or raw.bIsBoss == "true") and "boss" or "monsters",
            SpineTag = ExtractTagName(raw.SpineTag or ""),
            PortraitPath = raw.PortraitPath or "",
            IconTemplate = "Art/icons/monsters/%d.png",
            Attack = attrs.Attack or tonumber(raw.Attack) or 600,
            Defense = attrs.Defense or tonumber(raw.Defense) or 300,
            MaxHp = attrs.MaxHp or tonumber(raw.MaxHP) or 20000,
            Speed = attrs.Speed or tonumber(raw.Speed) or 100,
            FinalBonus = attrs.FinalBonus or 0,
            FinalReduction = attrs.FinalReduction or 0,
            Crit = attrs.Crit or tonumber(raw.Crit) or 0,
            Combo = attrs.Combo or tonumber(raw.Combo) or 0,
            Dodge = attrs.Dodge or tonumber(raw.Dodge) or 0,
            Counter = attrs.Counter or tonumber(raw.Counter) or 0,
            Stun = attrs.Stun or tonumber(raw.Stun) or 0,
            LifeSteal = attrs.LifeSteal or 0,
            AntiCrit = attrs.AntiCrit or 0,
            AntiCombo = attrs.AntiCombo or 0,
            AntiDodge = attrs.AntiDodge or 0,
            AntiCounter = attrs.AntiCounter or 0,
            AntiStun = attrs.AntiStun or 0,
            AntiLifeSteal = attrs.AntiLifeSteal or 0,
            NormalAttackSkillID = tonumber(raw.NormalAttackSkillID) or 0,
            ActiveSkillID = tonumber(raw.ActiveSkillID) or 0,
            PassiveSkillIDs = raw.PassiveSkillIDs or "",
            NormalAttackSkillTag = ExtractTagName(raw.NormalAttackSkillTag or ""),
            ActiveSkillTag = ExtractTagName(raw.ActiveSkillTag or ""),
            PassiveSkillTags = ExtractTagListText(raw.PassiveSkillTags or ""),
            DefaultPetID = tonumber(raw.DefaultPetID) or 0,
        })
        table.insert(M.Monsters, entry)
        table.insert(M.Occultisms, entry)
        M.MonstersByID[entry.MonsterID] = entry
    end
    table.sort(M.Monsters, SortPreferArt)
    table.sort(M.Occultisms, SortPreferArt)
end

-- 读取DT_Pet: 灵宠独立成表
local function LoadPets()
    local rowNames = UE.UCleanSoftTissueCommonLibrary.GetDataTableRowNames(DT_PET_PATH)
    if not rowNames then return end
    local total = rowNames:Length()
    for i = 1, total do
        local rowName = rowNames:Get(i)
        local raw = ReadTableRowMap(DT_PET_PATH, rowName)
        local id = tonumber(raw.PetID) or 0
        local entry = MakeDisplayEntry({
            RowName = tostring(rowName),
            ID = id,
            DisplayName = (raw.DisplayName and raw.DisplayName ~= "") and raw.DisplayName or ("#" .. tostring(id)),
            Category = "pets",
            SpineTag = ExtractTagName(raw.SpineTag or ""),
            PortraitPath = raw.PortraitPath or "",
            IconTemplate = "Art/icons/pets/%d.png",
            Attack = tonumber(raw.BonusAttack) or 0,
            Defense = tonumber(raw.BonusDefense) or 0,
            MaxHp = tonumber(raw.BonusMaxHP) or 0,
            Speed = 0,
            PetActiveSkillID = tonumber(raw.ActiveSkillID) or 0,
            PetActiveSkillTag = ExtractTagName(raw.ActiveSkillTag or ""),
            PetActionIntervalRounds = tonumber(raw.ActionIntervalRounds) or 0,
            BonusAttack = tonumber(raw.BonusAttack) or 0,
            BonusDefense = tonumber(raw.BonusDefense) or 0,
            BonusMaxHP = tonumber(raw.BonusMaxHP) or 0,
        })
        table.insert(M.Pets, entry)
        M.PetsByID[entry.MonsterID] = entry
    end
    table.sort(M.Pets, SortPreferArt)
end

-- 读取DT_Skill: 主角/灵宠/怪物共用
local function LoadSkills()
    local rowNames = UE.UCleanSoftTissueCommonLibrary.GetDataTableRowNames(DT_SKILL_PATH)
    if not rowNames then return end
    local total = rowNames:Length()
    for i = 1, total do
        local rowName = rowNames:Get(i)
        local raw = ReadTableRowMap(DT_SKILL_PATH, rowName)
        local skillId = tonumber(raw.SkillID) or 0
        local skill = {
            RowName = tostring(rowName),
            SkillID = skillId,
            DisplayName = (raw.DisplayName and raw.DisplayName ~= "") and raw.DisplayName or tostring(rowName),
            Category = raw.Category or "NormalAttack",
            TriggerTiming = raw.TriggerTiming or "ActiveCast",
            IconPath = raw.IconPath or "",
            EnergyCost = tonumber(raw.EnergyCost) or 0,
            CooldownRounds = tonumber(raw.CooldownRounds) or 0,
        }
        table.insert(M.Skills, skill)
        M.SkillsByID[skillId] = skill
    end
    table.sort(M.Skills, function(a, b) return a.SkillID < b.SkillID end)
end

-- 初始化读取真实DataTable配置
function M.EnsureLoaded()
    if bLoaded then return end
    bLoaded = true

    M.Monsters = {}
    M.Pets = {}
    M.Occultisms = {}
    M.Skills = {}
    M.MonstersByID = {}
    M.PetsByID = {}
    M.SkillsByID = {}

    LoadMonsters()
    LoadPets()
    LoadSkills()
    LoadPersistedSelection()

    if not M.PetsByID[M.State.SelectedPetID] and #M.Pets > 0 then
        M.State.SelectedPetID = M.Pets[1].MonsterID
    end
    if not M.MonstersByID[M.State.SelectedEnemyID] then
        if #M.Monsters > 0 then
            M.State.SelectedEnemyID = M.Monsters[1].MonsterID
        elseif #M.Pets > 0 then
            M.State.SelectedEnemyID = M.Pets[1].MonsterID
        end
    end
end

-- 强制重新读取数据表(导入新资源后调用)
function M.Reload()
    bLoaded = false
    M.EnsureLoaded()
end

function M.GetSelectedPet()
    M.EnsureLoaded()
    return M.PetsByID[M.State.SelectedPetID] or M.Pets[1]
end

function M.GetSelectedEnemy()
    M.EnsureLoaded()
    return M.MonstersByID[M.State.SelectedEnemyID] or M.Occultisms[1]
end

-- 敌方伴生灵宠: 显式选择优先, 否则读取怪物默认伴生宠(普通怪为0即2v1, Boss多为2v2)
function M.GetSelectedEnemyPet()
    M.EnsureLoaded()
    local enemyPetId = M.State.SelectedEnemyPetID or 0
    if enemyPetId <= 0 then
        local enemy = M.GetSelectedEnemy()
        enemyPetId = enemy and enemy.DefaultPetID or 0
    end
    if enemyPetId <= 0 then
        return nil
    end
    return M.PetsByID[enemyPetId]
end

-- 生成用于展示的图片帧路径(支持loop动画切换, 新表无序列帧时回退头像)
function M.GetAnimatedFramePath(entry, frameIndex)
    if not entry or not entry.ArtDir or entry.ArtDir == "" or (entry.FrameCount or 0) <= 0 then
        return entry and (entry.IconImage or entry.PortraitPath) or ""
    end
    local idx = math.floor(frameIndex) % entry.FrameCount
    return string.format("%s/%s/%04d.png", entry.ArtDir, entry.AnimSubdir or "stand", idx)
end

-- 计算综合展示战力(由真实属性估算, 仅作直观对比)
function M.ComputePower(attrs)
    if not attrs then return 0 end
    local atk = attrs.Attack or 0
    local def = attrs.Defense or 0
    local hp = attrs.MaxHp or 0
    local spd = attrs.Speed or 0
    return math.floor(atk * 2.5 + def * 1.5 + hp * 0.4 + spd * 6.0 + 0.5)
end

-- 返回当前可传入ScenarioBattle的完整真实对阵输入
function M.BuildBattleSetup()
    M.EnsureLoaded()
    local pet = M.GetSelectedPet()
    local enemy = M.GetSelectedEnemy()
    local enemyPet = M.GetSelectedEnemyPet()

    local enemyAtk = enemy and enemy.Attack or 1980
    local enemyDef = enemy and enemy.Defense or 1120
    local enemyHp = enemy and enemy.MaxHp or 11200
    local enemySpd = enemy and enemy.Speed or 210

    return {
        myselfName = M.Hero.Name,
        myselfCharTag = M.Hero.CharacterTag,
        myselfPetTag = pet and pet.SpineTag or "Unit.Spine.Pet.Fly",
        myselfPetId = pet and pet.MonsterID or 111001,
        myselfPetName = pet and pet.DisplayName or "灵狐",
        myselfPetIcon = pet and pet.IconImage or "",
        myselfPetPreview = pet and pet.PreviewImage or "",
        myselfPetActiveSkillId = pet and pet.PetActiveSkillID or 0,
        myselfPetActiveSkillTag = pet and pet.PetActiveSkillTag or "",
        myselfPetInterval = pet and pet.PetActionIntervalRounds or 0,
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
        myselfActiveSkillTag = M.Hero.ActiveSkillTag or "Battle.Skill.Active.ZhanXian",

        enemyName = enemy and enemy.DisplayName or "大孔雀明王",
        enemyCharTag = enemy and enemy.SpineTag or "Unit.Spine.Character.Enemy",
        enemyMonsterId = enemy and enemy.MonsterID or 100001,
        enemyIcon = enemy and enemy.IconImage or "",
        enemyPreview = enemy and enemy.PreviewImage or "",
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
        enemyNormalAttackSkillId = enemy and enemy.NormalAttackSkillID or 0,
        enemyActiveSkillId = enemy and enemy.ActiveSkillID or 0,
        enemyPassiveSkillIds = enemy and enemy.PassiveSkillIDs or "",
        enemyNormalAttackSkillTag = enemy and enemy.NormalAttackSkillTag or "",
        enemyActiveSkillTag = enemy and enemy.ActiveSkillTag or "",
        enemyPassiveSkillTags = enemy and enemy.PassiveSkillTags or "",

        enemyPetId = enemyPet and enemyPet.MonsterID or 0,
        enemyPetTag = enemyPet and enemyPet.SpineTag or "",
        enemyPetName = enemyPet and enemyPet.DisplayName or "",
        enemyPetIcon = enemyPet and enemyPet.IconImage or "",
        enemyPetActiveSkillId = enemyPet and enemyPet.PetActiveSkillID or 0,
        enemyPetActiveSkillTag = enemyPet and enemyPet.PetActiveSkillTag or "",
        enemyPetInterval = enemyPet and enemyPet.PetActionIntervalRounds or 0,

        roundCap = M.State.RoundCap or 30,
    }
end

--把标签名转成GameplayTag, 空名返回无效tag
local function MakeGameplayTag(name)
    local tag = UE.FGameplayTag()
    if name and name ~= "" then
        tag.TagName = name
    end
    return tag
end

--把"(10003,10004)"或"10003;10004"形式的文本拆成字符串列表
local function ParseTextList(text)
    local list = {}
    if not text or text == "" then
        return list
    end
    local normalized = string.gsub(text, "[%(%);]", ",")
    for token in string.gmatch(normalized, "[^,]+") do
        local trimmed = string.match(token, "^%s*(.-)%s*$")
        if trimmed and trimmed ~= "" then
            list[#list + 1] = trimmed
        end
    end
    return list
end

--向技能标签数组安全追加有效标签(C++侧SetPendingBattleUnit负责规范化与去重)
local function AddUniqueSkillTag(skillTags, tagName)
    if not skillTags or not tagName or tagName == "" then
        return
    end
    local tag = MakeGameplayTag(tagName)
    skillTags:Add(tag)
end

--直接经C++接口写入ScenarioBattle的待开战输入(规避Lua动态创建TMap<FGameplayTag,...>触发反射哈希断言)
function M.ApplyStartBattleDataToScenario(battleScenario, setup)
    if not (battleScenario and battleScenario.ClearPendingStartBattleData and battleScenario.SetPendingBattleUnit) then
        return false
    end
    local battleSetup = setup or M.BuildBattleSetup()
    battleScenario:ClearPendingStartBattleData(battleSetup.roundCap or 30)

    --1) 我方主角(含伴生灵宠基础三维加成)
    local myselfPetId = battleSetup.myselfPetId or 0
    local myselfChar = UE.FBattleUnitData()
    myselfChar.UnitName = battleSetup.myselfName or ""
    myselfChar.SpineTag = MakeGameplayTag(battleSetup.myselfCharTag or "Unit.Spine.Character.Friendly")
    myselfChar.VisualScale = 1.0
    myselfChar.Attributes.Attack = (battleSetup.myselfAttack or 0) + (myselfPetId > 0 and (battleSetup.myselfPetBonusAttack or 0) or 0)
    myselfChar.Attributes.Defense = (battleSetup.myselfDefense or 0) + (myselfPetId > 0 and (battleSetup.myselfPetBonusDefense or 0) or 0)
    myselfChar.Attributes.MaxHp = (battleSetup.myselfMaxHp or 0) + (myselfPetId > 0 and (battleSetup.myselfPetBonusMaxHp or 0) or 0)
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
    AddUniqueSkillTag(myselfChar.BattleSkillTags, "Battle.Skill.Normal.Default")
    AddUniqueSkillTag(myselfChar.BattleSkillTags, battleSetup.myselfActiveSkillTag or "Battle.Skill.Active.ZhanXian")
    AddUniqueSkillTag(myselfChar.BattleSkillTags, "Battle.Action.Counter")
    AddUniqueSkillTag(myselfChar.BattleSkillTags, "Battle.Action.Death")
    battleScenario:SetPendingBattleUnit(UE.EBattleTeam.Myself, "Battle.Unit.Myself.Character", myselfChar)

    if myselfPetId > 0 then
        local myselfPet = UE.FBattleUnitData()
        myselfPet.UnitName = battleSetup.myselfPetName or "灵宠"
        myselfPet.SpineTag = MakeGameplayTag(battleSetup.myselfPetTag or "Unit.Spine.Pet.Fly")
        myselfPet.VisualScale = 1.0
        myselfPet.Attributes.Attack = 0.0
        myselfPet.Attributes.Defense = 0.0
        myselfPet.Attributes.MaxHp = 1.0
        myselfPet.Attributes.Speed = 0.0
        local petSkillTag = battleSetup.myselfPetActiveSkillTag
        if not petSkillTag or petSkillTag == "" then
            petSkillTag = "Battle.Skill.Pet.Default"
        end
        AddUniqueSkillTag(myselfPet.BattleSkillTags, petSkillTag)
        battleScenario:SetPendingBattleUnit(UE.EBattleTeam.Myself, "Battle.Unit.Myself.Pet", myselfPet)
    end

    --2) 敌方主角与可选伴生灵宠
    local enemyChar = UE.FBattleUnitData()
    enemyChar.UnitName = battleSetup.enemyName or ""
    enemyChar.SpineTag = MakeGameplayTag(battleSetup.enemyCharTag or "Unit.Spine.Character.Enemy")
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

    local enemyNormalTag = battleSetup.enemyNormalAttackSkillTag
    if not enemyNormalTag or enemyNormalTag == "" then
        enemyNormalTag = "Battle.Skill.Normal.Default"
    end
    AddUniqueSkillTag(enemyChar.BattleSkillTags, enemyNormalTag)
    AddUniqueSkillTag(enemyChar.BattleSkillTags, battleSetup.enemyActiveSkillTag)
    for _, tagName in ipairs(ParseTextList(battleSetup.enemyPassiveSkillTags)) do
        AddUniqueSkillTag(enemyChar.BattleSkillTags, tagName)
    end
    AddUniqueSkillTag(enemyChar.BattleSkillTags, "Battle.Action.Counter")
    AddUniqueSkillTag(enemyChar.BattleSkillTags, "Battle.Action.Death")
    battleScenario:SetPendingBattleUnit(UE.EBattleTeam.Enemy, "Battle.Unit.Enemy.Character", enemyChar)

    local enemyPetId = battleSetup.enemyPetId or 0
    if enemyPetId > 0 then
        local enemyPet = UE.FBattleUnitData()
        enemyPet.UnitName = battleSetup.enemyPetName or "敌方灵宠"
        enemyPet.SpineTag = MakeGameplayTag(battleSetup.enemyPetTag or "Unit.Spine.Pet.Fly")
        enemyPet.VisualScale = 1.0
        enemyPet.Attributes.Attack = 0.0
        enemyPet.Attributes.Defense = 0.0
        enemyPet.Attributes.MaxHp = 1.0
        enemyPet.Attributes.Speed = 0.0
        local enemyPetSkillTag = battleSetup.enemyPetActiveSkillTag
        if not enemyPetSkillTag or enemyPetSkillTag == "" then
            enemyPetSkillTag = "Battle.Skill.Pet.Default"
        end
        AddUniqueSkillTag(enemyPet.BattleSkillTags, enemyPetSkillTag)
        battleScenario:SetPendingBattleUnit(UE.EBattleTeam.Enemy, "Battle.Unit.Enemy.Pet", enemyPet)
    end
    return true
end

return M
