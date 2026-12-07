--common/ui.lua - 共享UI工具，青岚Bento色板与场景桥接
local M = {}

local function srgb(c)
    local x = c / 255
    if x <= 0.04045 then return x / 12.92 end
    return ((x + 0.055) / 1.055) ^ 2.4
end

function M.Col(r, g, b, a)
    return UE.FLinearColor(srgb(r), srgb(g), srgb(b), (a or 255) / 255)
end

--青岚Bento亮色色板
M.Theme = {
    Paper       = M.Col(0xF4, 0xF2, 0xEC),
    Paper2      = M.Col(0xFA, 0xF9, 0xF5),
    Paper3      = M.Col(0xD4, 0xD1, 0xC6),
    Sheet       = M.Col(0xFF, 0xFF, 0xFF),
    Ink         = M.Col(0x1B, 0x24, 0x20),
    InkMid      = M.Col(0x5C, 0x67, 0x62),
    InkDim      = M.Col(0x8B, 0x97, 0x91),
    Rule        = M.Col(0xE6, 0xE4, 0xDC),
    Rule2       = M.Col(0xD4, 0xD1, 0xC6),
    QingluDeep  = M.Col(0x1F, 0x4F, 0x40),
    Qinglu      = M.Col(0x2C, 0x6B, 0x57),
    QingluFill  = M.Col(0xE7, 0xF1, 0xEC),
    QingluHover = M.Col(0xDC, 0xEB, 0xE3),
    QingluLine  = M.Col(0xCF, 0xE0, 0xD8),
    GoldFill    = M.Col(0xF7, 0xF0, 0xDA),
    GoldBorder  = M.Col(0xC9, 0xA2, 0x27),
    GoldText    = M.Col(0x8A, 0x6D, 0x12),
    Seal        = M.Col(0xC4, 0x54, 0x3E),
    SealSoft    = M.Col(0xF7, 0xE9, 0xE5),
    SilkBg      = M.Col(0xF4, 0xF2, 0xEC),
    White       = UE.FLinearColor(1, 1, 1, 1),
    Clear       = UE.FLinearColor(0, 0, 0, 0),
}

M.Visibility = { Visible = 0, Collapsed = 1, Hidden = 2, HitTestInvisible = 3, SelfHitTestInvisible = 4 }

--运行期跨场景UI会话态（默认主页定位与布阵传参）
M.RequestedMainTab = nil
M.PendingBattleSetup = nil

local UITextureCache = {}

--按名查找控件（经由CommonLibrary原生FindWidgetByName）
function M.W(host, name)
    if not host or not name then return nil end
    return UE.UCleanSoftTissueCommonLibrary.FindWidgetByName(host, name)
end

--显隐开关：按钮走Visible，其余控件走SelfHitTestInvisible，隐藏统一Collapsed
function M.Show(w, b)
    if not w then return end
    if not b then
        w:SetVisibility(M.Visibility.Collapsed)
        return
    end
    w:SetVisibility(w:IsA(UE.UButton) and M.Visibility.Visible or M.Visibility.SelfHitTestInvisible)
end

function M.SetText(w, text)
    if w then
        w:SetText(tostring(text or ""))
    end
end

function M.SetTextColor(w, color)
    if not w or not color then return end
    local Slate = UE.FSlateColor()
    Slate.SpecifiedColor = color
    w:SetColorAndOpacity(Slate)
end

--加载并绑定/Game/Art/ui下的已导入UTexture2D资产
function M.GetUITexture(shortName)
    if not shortName or shortName == "" then return nil end
    local cached = UITextureCache[shortName]
    if cached then return cached end
    local path = string.format("/Game/Art/ui/%s.%s", shortName, shortName)
    local tex = UE.UObject.Load(path)
    if tex then
        UITextureCache[shortName] = tex
    end
    return tex
end

function M.SetUITexture(imageWidget, shortName)
    if not imageWidget then return false end
    local tex = M.GetUITexture(shortName)
    if tex then
        imageWidget:SetBrushFromTexture(tex, false)
        return true
    end
    return false
end

--按磁盘相对路径设置PNG贴图，找不到时回退到/Game/Art/ui内置纹理
function M.SetImagePNG(imageWidget, diskPath, fallbackShortName)
    if not imageWidget then return false end
    if diskPath and diskPath ~= "" then
        if UE.UCleanSoftTissueCommonLibrary.SetImageBrushFromPNG(imageWidget, diskPath, false) then
            return true
        end
    end
    if fallbackShortName and fallbackShortName ~= "" then
        return M.SetUITexture(imageWidget, fallbackShortName)
    end
    return false
end

--开关图片控件的圆形裁剪（按控件高度自适应成圆，圆外透明）
function M.SetRoundClipping(imageWidget, bEnable)
    if not imageWidget then return end
    --原生库未重编译时没有该函数，此时跳过裁剪只保证头像仍能显示
    local setRoundClipping = UE.UCleanSoftTissueCommonLibrary.SetImageRoundClipping
    if setRoundClipping then
        setRoundClipping(imageWidget, bEnable and true or false)
    end
end

--设置圆框内的方形头像：裁成圆后贴图
function M.SetAvatarPNG(imageWidget, diskPath, fallbackShortName)
    if not imageWidget then return false end
    M.SetRoundClipping(imageWidget, true)
    return M.SetImagePNG(imageWidget, diskPath, fallbackShortName)
end

--打开控件的逐帧Tick：烤制的控件蓝图没有Tick事件节点，引擎默认不调度脚本Tick
--在Construct里调用
function M.EnableWidgetTick(widget)
    if not widget then return end
    --属性不可写时跳过
    local ok, err = pcall(function() widget.bHasScriptImplementedTick = true end)
    if not ok then
        UE.UCleanSoftTissueLogLibrary.Log(3, 2, "Common.UI::EnableWidgetTick set tick flag failed err=" .. tostring(err))
    end
end

--切换浅色按钮激活态（底色为纯白Brush时直接染色）
function M.SetButtonActive(btn, textWidget, bActive, activeBg, activeText, idleBg, idleText)
    if not btn then return end
    if bActive then
        btn:SetBackgroundColor(activeBg or M.Theme.Qinglu)
        M.SetTextColor(textWidget, activeText or M.Theme.Sheet)
    else
        btn:SetBackgroundColor(idleBg or M.Theme.Sheet)
        M.SetTextColor(textWidget, idleText or M.Theme.InkMid)
    end
end

--设置UImage纯色染色
function M.SetImageColor(imageWidget, color)
    if imageWidget and color then
        imageWidget:SetColorAndOpacity(color)
    end
end

--千分位整数（12480 -> "12,480"）
function M.Group(v)
    local num = tonumber(v) or 0
    local n = math.floor(math.abs(num) + 0.5)
    local s = tostring(n)
    local out = s:reverse():gsub("(%d%d%d)", "%1,"):reverse()
    out = out:gsub("^,", "")
    if num < 0 then out = "-" .. out end
    return out
end

--战报与调试通知环形缓冲
M.Notices = {}
local MAX_NOTICES = 50

function M.Notify(Message)
    table.insert(M.Notices, tostring(Message))
    while #M.Notices > MAX_NOTICES do table.remove(M.Notices, 1) end
end

function M.ClearNotices()
    M.Notices = {}
end

function M.GetRecentNotices(Count)
    local out = {}
    local total = #M.Notices
    local first = math.max(1, total - Count + 1)
    for i = first, total do
        table.insert(out, M.Notices[i])
    end
    return out
end

function M.Throttle(State, Dt, Interval)
    State.Acc = (State.Acc or 0) + Dt
    if Interval > 0 and State.Acc < Interval then
        return false
    end
    local elapsed = State.Acc
    State.Acc = 0
    return true, elapsed
end

function M.ActiveScenario(host)
    local Sub = UE.UCleanSoftTissueScenarioSubsystem.GetScenarioSubsystem(host)
    return Sub and Sub:GetActiveScenarioInstance() or nil
end

function M.SwitchScenario(self, TagName)
    local Sub = UE.UCleanSoftTissueScenarioSubsystem.GetScenarioSubsystem(self)
    if not Sub then
        UE.UCleanSoftTissueLogLibrary.Log(5, 2,
            "Common.UI::SwitchScenario subsystem not found tag=" .. tostring(TagName))
        return false
    end
    local Tag = UE.FGameplayTag()
    Tag.TagName = TagName
    local ok, err = Sub:SwitchScenario(Tag)
    if not ok then
        UE.UCleanSoftTissueLogLibrary.Log(5, 2,
            "Common.UI::SwitchScenario switch failed tag=" .. tostring(TagName) .. " error=" .. tostring(err))
    end
    return ok
end

return M
