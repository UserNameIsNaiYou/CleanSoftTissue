-- common/data.lua - 运行期读取DT_Monster/DT_Skill并维护真实布阵传参态
local M = {}

local DT_MONSTER_PATH = "/Game/Data/DT_Monster.DT_Monster"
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
}

M.Monsters = {}
M.Pets = {}
M.Occultisms = {}
M.Skills = {}
M.MonstersByID = {}

-- 玩家当前选定出战配置
M.State = {
    SelectedPetID = 111001,
    SelectedEnemyID = 124002,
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

-- 解析ExtraAnims里的额外待机动作帧数(如"idle=20,idle1=30")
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

-- 兼容DT_Monster里的旧spirits目录命名并映射到Content/Art实际occultisms目录
local function NormalizeArtPath(p)
    if not p or p == "" then return "" end
    p = string.gsub(p, "^Art/icons/spirits/", "Art/icons/occultisms/")
    p = string.gsub(p, "^Art/frames/spirits/", "Art/frames/occultisms/")
    return p
end

local function NormalizeMonsterRow(rowName, raw)
    local id = tonumber(raw.MonsterID) or 0
    local category = raw.Category or ""
    if category == "spirits" then
        category = "occultisms"
    end
    local artDir = NormalizeArtPath(raw.ArtDir or "")
    local portrait = NormalizeArtPath(raw.PortraitPath or "")
    local standFrames = tonumber(raw.StandFrames) or 0
    local extra = raw.ExtraAnims or ""
    local idleCount = ParseExtraAnimCount(extra, "idle")
    local animSub = "stand"
    local frameCount = standFrames
    if frameCount <= 0 and idleCount > 0 then
        animSub = "idle"
        frameCount = idleCount
    end
    -- 大多数精怪以idle目录存放序列帧
    if category == "occultisms" and idleCount > 0 then
        animSub = "idle"
        frameCount = idleCount
    elseif category == "players" and idleCount > 0 then
        animSub = "idle"
        frameCount = idleCount
    end
    -- 若表内PortraitPath缺省但磁盘存在occultisms图标, 自动兜底尝试标准路径
    if portrait == "" and category == "occultisms" and id > 0 then
        portrait = string.format("Art/icons/occultisms/%d.png", id)
    elseif portrait == "" and category == "pets" and id > 0 then
        portrait = string.format("Art/icons/pets/%d.png", id)
    end
    local frame0 = ""
    if artDir ~= "" and frameCount > 0 then
        frame0 = string.format("%s/%s/0000.png", artDir, animSub)
    end
    return {
        RowName = tostring(rowName),
        MonsterID = id,
        DisplayName = (raw.DisplayName and raw.DisplayName ~= "") and raw.DisplayName or ("#" .. tostring(id)),
        Category = category,
        PortraitPath = portrait,
        ArtDir = artDir,
        AnimSubdir = animSub,
        FrameCount = frameCount,
        PreviewImage = (frame0 ~= "" and frame0) or portrait,
        IconImage = (portrait ~= "" and portrait) or frame0,
        Attack = tonumber(raw.Attack) or 600,
        Defense = tonumber(raw.Defense) or 300,
        MaxHp = tonumber(raw.MaxHP) or 20000,
        Speed = tonumber(raw.Speed) or 100,
        Stun = tonumber(raw.Stun) or 0,
        Crit = tonumber(raw.Crit) or 0,
        Combo = tonumber(raw.Combo) or 0,
        Dodge = tonumber(raw.Dodge) or 0,
        HasArt = (portrait ~= "" or frame0 ~= ""),
    }
end

local function SortPreferArt(a, b)
    if a.HasArt ~= b.HasArt then
        return a.HasArt
    end
    return a.MonsterID < b.MonsterID
end

-- 解析并加载一次持久化配置(只保存选中的PetID/EnemyID/RoundCap)
local function LoadPersistedSelection()
    local raw = UE.UCleanSoftTissueCommonLibrary.SaveRead()
    if not raw or raw == "" then return end
    local pet = string.match(raw, '"selectedPetId"%s*:%s*(%d+)')
    local enemy = string.match(raw, '"selectedEnemyId"%s*:%s*(%d+)')
    local cap = string.match(raw, '"roundCap"%s*:%s*(%d+)')
    if pet then M.State.SelectedPetID = tonumber(pet) end
    if enemy then M.State.SelectedEnemyID = tonumber(enemy) end
    if cap then M.State.RoundCap = math.max(10, math.min(30, tonumber(cap))) end
end

function M.SaveSelection()
    local payload = string.format(
        '{"selectedPetId":%d,"selectedEnemyId":%d,"roundCap":%d}',
        M.State.SelectedPetID or 111001,
        M.State.SelectedEnemyID or 124002,
        M.State.RoundCap or 30
    )
    UE.UCleanSoftTissueCommonLibrary.SaveWrite(payload)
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

    local monsterNames = UE.UCleanSoftTissueCommonLibrary.GetDataTableRowNames(DT_MONSTER_PATH)
    if monsterNames then
        local total = monsterNames:Length()
        for i = 1, total do
            local rname = monsterNames:Get(i)
            local raw = ReadTableRowMap(DT_MONSTER_PATH, rname)
            local entry = NormalizeMonsterRow(rname, raw)
            table.insert(M.Monsters, entry)
            M.MonstersByID[entry.MonsterID] = entry
            if entry.Category == "pets" then
                table.insert(M.Pets, entry)
            elseif entry.Category == "occultisms" then
                table.insert(M.Occultisms, entry)
            elseif entry.Category == "players" and entry.MonsterID == 140501 then
                if entry.ArtDir ~= "" then
                    M.Hero.ArtDir = entry.ArtDir
                end
                if entry.FrameCount > 0 then
                    M.Hero.IdleFrames = entry.FrameCount
                end
            end
        end
    end

    table.sort(M.Pets, SortPreferArt)
    table.sort(M.Occultisms, SortPreferArt)

    local skillNames = UE.UCleanSoftTissueCommonLibrary.GetDataTableRowNames(DT_SKILL_PATH)
    if skillNames then
        local total = skillNames:Length()
        for i = 1, total do
            local rname = skillNames:Get(i)
            local raw = ReadTableRowMap(DT_SKILL_PATH, rname)
            table.insert(M.Skills, {
                RowName = tostring(rname),
                SkillID = tonumber(raw.SkillID) or 0,
                DisplayName = (raw.DisplayName and raw.DisplayName ~= "") and raw.DisplayName or tostring(rname),
                SkillType = raw.SkillType or "active",
                IconPath = raw.IconPath or "",
                CD = tonumber(raw.CD) or 0,
                EnergyCost = tonumber(raw.EnergyCost) or 0,
                Damage = tonumber(raw.Damage) or 0,
            })
        end
        table.sort(M.Skills, function(a, b) return a.SkillID < b.SkillID end)
    end

    LoadPersistedSelection()

    if not M.MonstersByID[M.State.SelectedPetID] and #M.Pets > 0 then
        M.State.SelectedPetID = M.Pets[1].MonsterID
    end
    if not M.MonstersByID[M.State.SelectedEnemyID] then
        if #M.Occultisms > 0 then
            M.State.SelectedEnemyID = M.Occultisms[1].MonsterID
        elseif #M.Pets > 0 then
            M.State.SelectedEnemyID = M.Pets[1].MonsterID
        end
    end
end

function M.GetSelectedPet()
    M.EnsureLoaded()
    return M.MonstersByID[M.State.SelectedPetID] or M.Pets[1]
end

function M.GetSelectedEnemy()
    M.EnsureLoaded()
    return M.MonstersByID[M.State.SelectedEnemyID] or M.Occultisms[1] or M.Pets[1]
end

-- 生成用于展示的图片帧路径(支持loop动画切换)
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
    local enemyName = enemy and enemy.DisplayName or "大孔雀明王"
    local enemyAtk = enemy and enemy.Attack or 1980
    local enemyDef = enemy and enemy.Defense or 1120
    local enemyHp = enemy and enemy.MaxHp or 11200
    local enemySpd = enemy and enemy.Speed or 210

    return {
        myselfName = M.Hero.Name,
        myselfCharTag = M.Hero.CharacterTag,
        myselfPetTag = "Unit.Spine.Pet.Fly",
        myselfPetId = pet and pet.MonsterID or 111001,
        myselfPetName = pet and pet.DisplayName or "灵狐",
        myselfPetIcon = pet and pet.IconImage or "",
        myselfPetPreview = pet and pet.PreviewImage or "",
        myselfAttack = M.Hero.Attack,
        myselfDefense = M.Hero.Defense,
        myselfMaxHp = M.Hero.MaxHp,
        myselfSpeed = M.Hero.Speed,
        myselfFinalBonus = M.Hero.FinalBonus,
        myselfFinalReduction = M.Hero.FinalReduction,

        enemyName = enemyName,
        enemyCharTag = "Unit.Spine.Character.Enemy",
        enemyPetTag = "",
        enemyMonsterId = enemy and enemy.MonsterID or 124002,
        enemyIcon = enemy and enemy.IconImage or "",
        enemyPreview = enemy and enemy.PreviewImage or "",
        enemyEntry = enemy,
        enemyAttack = enemyAtk,
        enemyDefense = enemyDef,
        enemyMaxHp = enemyHp,
        enemySpeed = enemySpd,

        roundCap = M.State.RoundCap or 30,
    }
end

return M
