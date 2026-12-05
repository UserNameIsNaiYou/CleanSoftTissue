--WBP_GM.lua - 千里江山浅色卷轴版GM调试抽屉（通过UCleanSoftTissueGMLibrary与CheatManager执行真实GM命令）
local M = UnLua.Class()
local UI = require "common.ui"

local function GetState(self)
    if not self._S then
        self._S = { bBound = false, bWindowVisible = false, Page = 0, GmLines = {} }
    end
    return self._S
end

local function GetRefs(self)
    if not self._Refs then
        self._Refs = {}
    end
    return self._Refs
end

local function Text(self, name)
    local w = UI.W(self, name)
    return w and tostring(w:GetText() or "") or ""
end

local function RefreshGmLines(self)
    local S = GetState(self)
    local Refs = GetRefs(self)
    if not Refs.GmTexts then return end
    for i = 1, 3 do
        local t = Refs.GmTexts[i]
        if t then
            local msg = S.GmLines[#S.GmLines - (3 - i)]
            t:SetText(msg or "")
        end
    end
end

local function PushGmLine(self, msg)
    local S = GetState(self)
    table.insert(S.GmLines, tostring(msg or ""))
    while #S.GmLines > 50 do
        table.remove(S.GmLines, 1)
    end
    RefreshGmLines(self)
end

local function GetGMManager(self)
    if UE.UCleanSoftTissueGMLibrary and UE.UCleanSoftTissueGMLibrary.GetGMCheatManager then
        local gm = UE.UCleanSoftTissueGMLibrary.GetGMCheatManager(self)
        if gm then
            return gm
        end
    end
    local world = self and self:GetWorld() or nil
    local controller = world and UE.UGameplayStatics.GetPlayerController(world, 0) or nil
    return controller and controller.CheatManager or nil
end

local function Exec(self, commandTag, ...)
    if not commandTag or commandTag == "" then
        return
    end
    local full = commandTag
    if string.sub(commandTag, 1, 3) ~= "GM." then
        full = "GM." .. commandTag
    end
    local gm = GetGMManager(self)
    if not gm then
        PushGmLine(self, "GM unavailable (no cheat manager)")
        return
    end

    local tag = UE.FGameplayTag()
    tag.TagName = full
    local args = UE.TArray("")
    local argCount = select("#", ...)
    for i = 1, argCount do
        args:Add(tostring(select(i, ...)))
    end

    local result = gm:ExecuteCommand(tag, args)
    local resultStr = tostring(result or "")
    PushGmLine(self, resultStr ~= "" and resultStr or ("Executed: " .. full))
end

function M:ShowPage(page)
    local S = GetState(self)
    local Refs = GetRefs(self)
    S.Page = page
    for i = 0, 3 do
        local panel = Refs.Pages and Refs.Pages[i + 1] or nil
        if panel then
            panel:SetVisibility(i == page and UI.Visibility.SelfHitTestInvisible or UI.Visibility.Collapsed)
        end
    end
end

function M:ToggleWindow()
    local S = GetState(self)
    local Refs = GetRefs(self)
    S.bWindowVisible = not S.bWindowVisible
    if Refs.GMWindow then
        Refs.GMWindow:SetVisibility(S.bWindowVisible and UI.Visibility.SelfHitTestInvisible or UI.Visibility.Collapsed)
    end
end

local function Bind(self)
    local S = GetState(self)
    if S.bBound then return end
    S.bBound = true

    local Refs = GetRefs(self)
    Refs.GMWindow = UI.W(self, "GMWindow")
    Refs.Pages = { UI.W(self, "Panel_Page_0"), UI.W(self, "Panel_Page_1"), UI.W(self, "Panel_Page_2"), UI.W(self, "Panel_Page_3") }
    Refs.GmTexts = { UI.W(self, "Txt_Gm_0"), UI.W(self, "Txt_Gm_1"), UI.W(self, "Txt_Gm_2") }
    Refs.InputCmd = UI.W(self, "Input_Command")

    local btnToggle = UI.W(self, "Btn_GMToggle")
    if btnToggle then btnToggle.OnClicked:Add(self, function() self:ToggleWindow() end) end
    local btnClose = UI.W(self, "Btn_GMClose")
    if btnClose then btnClose.OnClicked:Add(self, function() self:ToggleWindow() end) end

    for i = 0, 3 do
        local btn = UI.W(self, "Btn_Page_" .. i)
        if btn then btn.OnClicked:Add(self, function() self:ShowPage(i) end) end
    end
    self:ShowPage(0)

    local btnHelp = UI.W(self, "Btn_GM_Help")
    if btnHelp then
        btnHelp.OnClicked:Add(self, function()
            local gm = GetGMManager(self)
            if not gm then
                PushGmLine(self, "GM help unavailable (no cheat manager)")
                return
            end
            local descs = gm:GetCommandList()
            local lines = {}
            local count = descs and descs:Length() or 0
            for i = 1, math.min(count, 10) do
                local desc = descs:Get(i)
                lines[#lines + 1] = tostring(desc.GMGamePlayTag.TagName)
            end
            PushGmLine(self, "Commands: " .. table.concat(lines, " | "))
        end)
    end

    local btnExec = UI.W(self, "Btn_Exec")
    if btnExec then
        btnExec.OnClicked:Add(self, function()
            local raw = Text(self, "Input_Command"):match("^%s*(.-)%s*$") or ""
            if raw == "" then return end
            local parts = {}
            for token in raw:gmatch("%S+") do table.insert(parts, token) end
            Exec(self, parts[1], table.unpack(parts, 2))
        end)
    end
end

function M:Construct()
    Bind(self)
end

function M:Destruct()
    self._S = nil
    self._Refs = nil
end

return M
