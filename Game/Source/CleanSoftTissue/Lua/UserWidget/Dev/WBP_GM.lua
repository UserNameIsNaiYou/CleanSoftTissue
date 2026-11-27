-- WBP_GM.lua - 千里江山浅色卷轴版GM调试抽屉(清理失效UILibrary引用, 保留CheatManager命令通道)
local M = UnLua.Class()
local UI = require "common.ui"

local S = { bBound = false, bWindowVisible = false, Page = 0, Instance = nil, GmLines = {} }
local Refs = {}

local function Text(name)
    local w = UI.W(S.Instance, name)
    return w and w:GetText() or ""
end

local function Exec(commandTag, ...)
    local full = commandTag
    if string.sub(commandTag, 1, 3) ~= "GM." then
        full = "GM." .. commandTag
    end
    local self = S.Instance
    local world = self and self:GetWorld() or nil
    local controller = world and world:GetFirstPlayerController() or nil
    if not controller then
        UI.Notify("GM: no player controller")
        return
    end
    controller:ExecuteGMCommandByName(full, { ... })
end

local function RefreshGmLines()
    for i = 1, 3 do
        local t = Refs.GmTexts[i]
        if t then
            local msg = S.GmLines[#S.GmLines - (3 - i)]
            t:SetText(msg or "")
        end
    end
end

function M.ShowPage(page)
    S.Page = page
    for i = 0, 3 do
        local panel = Refs.Pages[i + 1]
        if panel then
            panel:SetVisibility(i == page and UI.Visibility.SelfHitTestInvisible or UI.Visibility.Collapsed)
        end
    end
end

function M.ToggleWindow()
    S.bWindowVisible = not S.bWindowVisible
    if Refs.GMWindow then
        Refs.GMWindow:SetVisibility(S.bWindowVisible and UI.Visibility.SelfHitTestInvisible or UI.Visibility.Collapsed)
    end
end

local function Bind(self)
    if S.bBound then return end
    S.bBound = true

    Refs.GMWindow = UI.W(self, "GMWindow")
    Refs.Pages = { UI.W(self, "Panel_Page_0"), UI.W(self, "Panel_Page_1"), UI.W(self, "Panel_Page_2"), UI.W(self, "Panel_Page_3") }
    Refs.GmTexts = { UI.W(self, "Txt_Gm_0"), UI.W(self, "Txt_Gm_1"), UI.W(self, "Txt_Gm_2") }
    Refs.InputCmd = UI.W(self, "Input_Command")

    local btnToggle = UI.W(self, "Btn_GMToggle")
    if btnToggle then btnToggle.OnClicked:Add(self, function() M.ToggleWindow() end) end
    local btnClose = UI.W(self, "Btn_GMClose")
    if btnClose then btnClose.OnClicked:Add(self, function() M.ToggleWindow() end) end

    for i = 0, 3 do
        local btn = UI.W(self, "Btn_Page_" .. i)
        if btn then btn.OnClicked:Add(self, function() M.ShowPage(i) end) end
    end
    M.ShowPage(0)

    local btnHelp = UI.W(self, "Btn_GM_Help")
    if btnHelp then
        btnHelp.OnClicked:Add(self, function()
            --GetFirstPlayerController与GetGMCheatManager都不是反射函数, UnLua调不到, 改走游戏静态库与控制器上的CheatManager属性
            local world = S.Instance and S.Instance:GetWorld() or nil
            local controller = world and UE.UGameplayStatics.GetPlayerController(world, 0) or nil
            local gm = controller and controller.CheatManager or nil
            if not gm then
                table.insert(S.GmLines, "GM help unavailable (no cheat manager)")
                RefreshGmLines()
                return
            end
            local descs = gm:GetCommandList()
            local lines = {}
            local count = descs and descs:Length() or 0
            for i = 1, math.min(count, 10) do
                local desc = descs:Get(i)
                --FGameplayTag在UnLua下是结构体, 标签文本在TagName字段
                lines[#lines + 1] = tostring(desc.GMGamePlayTag.TagName)
            end
            table.insert(S.GmLines, "Commands: " .. table.concat(lines, " | "))
            RefreshGmLines()
        end)
    end

    local btnExec = UI.W(self, "Btn_Exec")
    if btnExec then
        btnExec.OnClicked:Add(self, function()
            local raw = Text("Input_Command"):match("^%s*(.-)%s*$") or ""
            if raw == "" then return end
            local parts = {}
            for token in raw:gmatch("%S+") do table.insert(parts, token) end
            Exec(parts[1], table.unpack(parts, 2))
        end)
    end
end

local function RegisterCppBridge(self)
    _G.CSTGMEvents = {
        OnGMResult = function(msg)
            table.insert(S.GmLines, tostring(msg))
            while #S.GmLines > 50 do table.remove(S.GmLines, 1) end
            RefreshGmLines()
        end,
    }
    S.Instance = self
end

function M:Construct()
    Bind(self)
    RegisterCppBridge(self)
end

function M:Destruct()
    _G.CSTGMEvents = nil
    S.Instance = nil
    S.bBound = false
    Refs = {}
end

return M
