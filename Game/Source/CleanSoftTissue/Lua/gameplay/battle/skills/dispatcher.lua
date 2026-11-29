--gameplay/battle/skills/dispatcher.lua: 战斗GA的Lua定制钩子统一分发器
--契约: DT_Skill中配置了LuaModulePath的技能, C++ BattleGA在以下钩子按需调本模块:
--  OnGranted(self, ga), OnActivate(self, ga), OnHitFrame(self, ga), OnAnimComplete(self, ga), OnEnd(self, ga, bWasCancelled)
--返回值语义: 钩子未定义或显式返回false -> 回退C++默认配置逻辑; 返回true或nil -> 视为Lua已接管该钩子.

local M = {}

local Instances = {}
local InlineSkillModules = {}

local function LogBattle(level, text)
    if UE and UE.UCleanSoftTissueLogLibrary then
        UE.UCleanSoftTissueLogLibrary.Log(2, level, text)
    end
end

--加载技能Lua模块, 优先查内存注册表(便于热修或测试), 再走require
local function ResolveSkillModule(modulePath)
    if not modulePath or modulePath == "" then
        return nil
    end
    local inlineModule = InlineSkillModules[modulePath]
    if type(inlineModule) == "table" then
        return inlineModule
    end
    local ok, loaded = pcall(require, modulePath)
    if not ok then
        LogBattle(2, string.format("BattleSkillDispatcher::ResolveSkillModule require failed path=%s err=%s",
            tostring(modulePath), tostring(loaded)))
        return nil
    end
    if type(loaded) ~= "table" then
        LogBattle(1, string.format("BattleSkillDispatcher::ResolveSkillModule module did not return table path=%s",
            tostring(modulePath)))
        return nil
    end
    return loaded
end

--按GA对象获取或创建独立实例状态表, 避免同一技能同时授予双方时状态串扰
local function GetOrCreateInstance(ga, modulePath, skillModule)
    local inst = Instances[ga]
    if inst and inst.ModulePath == modulePath then
        return inst
    end
    inst = setmetatable({
        ModulePath = modulePath,
        State = {},
    }, { __index = skillModule })
    Instances[ga] = inst
    return inst
end

--由C++ UCleanSoftTissueBattleGA::TryDispatchLuaHook调用
function M.DispatchHook(ga, modulePath, hookName, extraFlag)
    if not ga or not modulePath or modulePath == "" or not hookName or hookName == "" then
        return false
    end
    local skillModule = ResolveSkillModule(modulePath)
    if not skillModule then
        return false
    end

    local hookFunc = skillModule[hookName]
    if type(hookFunc) ~= "function" then
        return false
    end

    local instance = GetOrCreateInstance(ga, modulePath, skillModule)
    local ok, handled = pcall(hookFunc, instance, ga, extraFlag)
    if not ok then
        LogBattle(2, string.format("BattleSkillDispatcher::DispatchHook error path=%s hook=%s err=%s",
            tostring(modulePath), tostring(hookName), tostring(handled)))
        return false
    end
    if handled == false then
        return false
    end
    return true
end

--由C++ UCleanSoftTissueBattleGA::OnRemoveAbility调用, 及时释放实例状态表
function M.ReleaseInstance(ga)
    if ga then
        Instances[ga] = nil
    end
end

--热修或测试用: 内存注册一个技能Lua模块表
function M.RegisterInlineSkill(modulePath, skillTable)
    if modulePath and modulePath ~= "" and type(skillTable) == "table" then
        InlineSkillModules[modulePath] = skillTable
    end
end

--热修或测试用: 注销内存技能模块表
function M.UnregisterInlineSkill(modulePath)
    if modulePath then
        InlineSkillModules[modulePath] = nil
    end
end

return M
