-- common/ui.lua - Hallmark v2.0 宋院宣卷共享UI工具,色板与场景桥接
local M = {}

local function srgb(c)
    local x = c / 255
    if x <= 0.04045 then return x / 12.92 end
    return ((x + 0.055) / 1.055) ^ 2.4
end

function M.Col(r, g, b, a)
    return UE.FLinearColor(srgb(r), srgb(g), srgb(b), (a or 255) / 255)
end

-- Hallmark v2.0 宋院宣卷 (Atelier / 千里青绿) 亮色色板
M.Theme = {
    Paper       = M.Col(0xF6, 0xF0, 0xE3),
    Paper2      = M.Col(0xED, 0xE6, 0xD5),
    Paper3      = M.Col(0xE2, 0xD9, 0xC5),
    Sheet       = M.Col(0xFC, 0xF9, 0xF1),
    Ink         = M.Col(0x11, 0x1B, 0x1C),
    InkMid      = M.Col(0x2B, 0x3B, 0x3C),
    InkDim      = M.Col(0x56, 0x67, 0x68),
    Rule        = M.Col(0xC8, 0xC0, 0xAF),
    Rule2       = M.Col(0x1D, 0x56, 0x58),
    QingluDeep  = M.Col(0x0F, 0x38, 0x3A),
    Qinglu      = M.Col(0x1B, 0x5D, 0x60),
    QingluFill  = M.Col(0xD3, 0xE9, 0xE5),
    QingluHover = M.Col(0xC3, 0xE0, 0xDB),
    QingluLine  = M.Col(0x1D, 0x56, 0x58),
    GoldFill    = M.Col(0xF9, 0xF2, 0xDF),
    GoldBorder  = M.Col(0xB9, 0x8B, 0x38),
    GoldText    = M.Col(0x8F, 0x60, 0x12),
    Seal        = M.Col(0xB3, 0x34, 0x29),
    SealSoft    = M.Col(0xF6, 0xDF, 0xDB),
    SilkBg      = M.Col(0xFC, 0xF9, 0xF1),
    White       = UE.FLinearColor(1, 1, 1, 1),
    Clear       = UE.FLinearColor(0, 0, 0, 0),
}

M.Visibility = { Visible = 0, Collapsed = 1, Hidden = 2, HitTestInvisible = 3, SelfHitTestInvisible = 4 }

-- 运行期跨场景UI会话态(默认主页定位与布阵传参)
M.RequestedMainTab = nil
M.PendingBattleSetup = nil

local UITextureCache = {}

-- 按名查找控件(经由CommonLibrary原生FindWidgetByName)
function M.W(host, name)
    if not host or not name then return nil end
    return UE.UCleanSoftTissueCommonLibrary.FindWidgetByName(host, name)
end

-- 显隐开关: 按钮走Visible, 其余控件走SelfHitTestInvisible, 隐藏统一Collapsed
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

-- 加载并绑定/Game/Art/ui下的已导入UTexture2D资产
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

-- 按磁盘相对路径设置PNG贴图, 找不到时回退到/Game/Art/ui内置纹理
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

--开关图片控件的圆形裁剪(按控件高度自适应成圆, 圆外透明)
function M.SetRoundClipping(imageWidget, bEnable)
    if not imageWidget then return end
    --原生库未重编译时没有该函数, 此时跳过裁剪只保证头像仍能显示
    local setRoundClipping = UE.UCleanSoftTissueCommonLibrary.SetImageRoundClipping
    if setRoundClipping then
        setRoundClipping(imageWidget, bEnable and true or false)
    end
end

--设置圆框内的方形头像: 先裁成圆再贴图, 避免图标尖角盖住圆框描边
function M.SetAvatarPNG(imageWidget, diskPath, fallbackShortName)
    if not imageWidget then return false end
    M.SetRoundClipping(imageWidget, true)
    return M.SetImagePNG(imageWidget, diskPath, fallbackShortName)
end

--打开控件的逐帧Tick: 烤制的控件蓝图没有Tick事件节点, 引擎默认不调度脚本Tick
--必须在Construct里调用: 引擎在Construct之后立即执行UpdateCanTick, 读到该开关才会让控件逐帧Tick
function M.EnableWidgetTick(widget)
    if not widget then return end
    --属性不可写时不能让构造流程中断, 否则整个界面起不来
    local ok, err = pcall(function() widget.bHasScriptImplementedTick = true end)
    if not ok then
        UE.UCleanSoftTissueLogLibrary.Log(3, 2, "Common.UI::EnableWidgetTick set tick flag failed err=" .. tostring(err))
    end
end

-- 切换浅色按钮激活态(底色为纯白Brush时直接染色)
function M.SetButtonActive(btn, textWidget, bActive, activeBg, activeText, idleBg, idleText)
    if not btn then return end
    if bActive then
        btn:SetBackgroundColor(activeBg or M.Theme.Qinglu)
        M.SetTextColor(textWidget, activeText or M.Theme.Sheet)
    else
        btn:SetBackgroundColor(idleBg or M.Theme.Paper)
        M.SetTextColor(textWidget, idleText or M.Theme.InkMid)
    end
end

-- 设置UImage纯色染色
function M.SetImageColor(imageWidget, color)
    if imageWidget and color then
        imageWidget:SetColorAndOpacity(color)
    end
end

-- 千分位整数(12480 -> "12,480")
function M.Group(v)
    local num = tonumber(v) or 0
    local n = math.floor(math.abs(num) + 0.5)
    local s = tostring(n)
    local out = s:reverse():gsub("(%d%d%d)", "%1,"):reverse()
    out = out:gsub("^,", "")
    if num < 0 then out = "-" .. out end
    return out
end

-- 战报与调试通知环形缓冲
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
