--UserWidget/XunDao/WBP_XunDaoMail.lua - 离线汇总：逐条领取，不做一键领取
local M = UnLua.Class()
local Shared = require "UserWidget.XunDao.shared"

local S = { bBound = false }

--按当前邮件列表刷新两行白模邮件，下标从0开始
local function Refresh(self)
    local economy = Shared.Economy(self)
    if not economy then
        return
    end
    local count = economy:GetOfflineMailCount()
    Shared.SetText(self, "Txt_MailNotice", string.format("共 %d 封 · 逐条领取，不做一键领取。", count))

    for index = 1, 2 do
        local nameWidget = string.format("Txt_MailName_%d", index)
        local rewardWidget = string.format("Txt_MailReward_%d", index)
        local timeWidget = string.format("Txt_MailTime_%d", index)
        if index <= count then
            local mail = economy:GetOfflineMailAt(index - 1)
            Shared.SetText(self, nameWidget, string.format("模拟离线 · 第 %d 封", index))
            Shared.SetText(self, timeWidget, string.format("离线 %d 秒", math.floor(mail.OfflineSeconds)))
            if mail.bClaimed then
                Shared.SetText(self, rewardWidget, "已领取")
            else
                Shared.SetText(self, rewardWidget, string.format("+%s 灵光", Shared.Grouped(mail.SpiritLightReward)))
            end
        else
            Shared.SetText(self, nameWidget, "无邮件")
            Shared.SetText(self, timeWidget, "-")
            Shared.SetText(self, rewardWidget, "-")
        end
    end
end

local function Bind(self)
    if S.bBound then
        return
    end
    S.bBound = true

    Shared.BindModalClose(self, "Btn_CloseMail", "XunDaoMail")

    for index = 1, 2 do
        local buttonName = string.format("Btn_ClaimMail_%d", index)
        Shared.Bind(self, buttonName, function()
            local economy = Shared.Economy(self)
            if not economy then
                return
            end
            local mail = economy:GetOfflineMailAt(index - 1)
            if mail.MailID ~= "" then
                economy:ClaimOfflineMail(mail.MailID)
                Refresh(self)
            end
        end)
    end
end

function M:Construct()
    Bind(self)
    Refresh(self)
end

function M:Destruct()
    S.bBound = false
end

return M
