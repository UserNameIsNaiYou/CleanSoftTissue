--UserWidget/XunDao/WBP_XunDaoBattleReport.lua - 失败战报：伤害占比、主角承伤、死因与倒计时
local M = UnLua.Class()
local Shared = require "UserWidget.XunDao.shared"

local S = { bBound = false, Report = nil, AutoRetrySeconds = 2.5 }

--把战报数据刷到弹窗控件
local function ApplyReport(self)
    local report = S.Report
    if not report then
        return
    end
    Shared.SetText(self, "Txt_TakenValue", Shared.Grouped(report.HeroDamageTaken or 0))
    Shared.SetText(self, "Txt_KillerValue", string.format("%s · %s",
        report.KillerUnitName ~= "" and report.KillerUnitName or "未记录",
        report.LethalSkillName ~= "" and report.LethalSkillName or "未记录"))
    Shared.SetText(self, "Txt_Countdown", string.format("%.1f 秒后自动重开本层", S.AutoRetrySeconds))

    local shares = report.DamageShares
    if not shares then
        return
    end
    for index = 1, 3 do
        local entry = Shared.ArrayGet(shares, index)
        local nameWidget = string.format("Txt_ShareName_%d", index)
        local valueWidget = string.format("Txt_ShareValue_%d", index)
        if entry then
            Shared.SetText(self, nameWidget, entry.UnitName)
            Shared.SetText(self, valueWidget, string.format("%d%%", math.floor((entry.Percent or 0) * 100)))
        else
            Shared.SetText(self, nameWidget, "-")
            Shared.SetText(self, valueWidget, "0%")
        end
    end
end

--面板每次显示前由外部填入战报，这里只做兜底
function M:SetReport(report, autoRetrySeconds)
    S.Report = report
    if autoRetrySeconds and autoRetrySeconds > 0 then
        S.AutoRetrySeconds = autoRetrySeconds
    end
    ApplyReport(self)
end

local function Bind(self)
    if S.bBound then
        return
    end
    S.bBound = true

    Shared.BindModalClose(self, "Btn_CloseReport", "XunDaoBattleReport")
    Shared.Bind(self, "Btn_RetryNow", function()
        --场景侧倒计时归零后会自动重开本层，这里只提前收起战报
        Shared.HideModal(self, "XunDaoBattleReport")
    end)
end

function M:Construct()
    Bind(self)
    ApplyReport(self)
end

function M:Destruct()
    S.bBound = false
    S.Report = nil
end

return M
