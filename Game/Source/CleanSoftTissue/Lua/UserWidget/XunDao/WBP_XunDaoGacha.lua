--UserWidget/XunDao/WBP_XunDaoGacha.lua - 抽卡页：四池切换、单抽十连与保底展示
local M = UnLua.Class()
local Shared = require "UserWidget.XunDao.shared"

local S = { bBound = false, CurrentPool = 0 }

--池索引顺序与EXunDaoPoolType一致
local PoolTabs = {
    { Button = "Btn_PoolEquip", Index = 0, Title = "装备池", Sub = "12 部位 · 纯属性 · 随机部位" },
    { Button = "Btn_PoolSkill", Index = 1, Title = "招式池", Sub = "5 类 · 1 槽 · 满能释放" },
    { Button = "Btn_PoolArt",   Index = 2, Title = "秘术池", Sub = "3 触发 × 3 效果" },
    { Button = "Btn_PoolPet",   Index = 3, Title = "灵宠池", Sub = "0/1 出战 · 可换站位" },
}

local function RefreshPool(self)
    local gacha = Shared.Gacha(self)
    if not gacha then
        return
    end
    local poolType = S.CurrentPool
    local cost = gacha:GetPullCost(poolType)
    local pity = gacha:GetPityCounter(poolType)
    local unlockFloor = gacha:GetPoolUnlockFloor(poolType)
    local unlocked = gacha:IsPoolUnlocked(poolType)

    Shared.SetText(self, "Txt_PosterTitle", PoolTabs[S.CurrentPool + 1].Title)
    Shared.SetText(self, "Txt_PosterSub", PoolTabs[S.CurrentPool + 1].Sub)
    Shared.SetText(self, "Txt_Pity", string.format("软保底 %d / 50", pity))
    Shared.SetText(self, "Txt_InfoCost", string.format("单抽 / 十连 同价 %d 灵光", math.floor(cost)))
    if not unlocked then
        Shared.SetText(self, "Txt_InfoNotice", string.format("该池需最高通关第 %d 层解锁。", unlockFloor))
    else
        Shared.SetText(self, "Txt_InfoNotice", "结果逐件翻开；单抽就是长度为 1 的队列。")
    end
end

local function Bind(self)
    if S.bBound then
        return
    end
    S.bBound = true

    for _, tab in ipairs(PoolTabs) do
        Shared.Bind(self, tab.Button, function()
            S.CurrentPool = tab.Index
            RefreshPool(self)
        end)
    end

    Shared.Bind(self, "Btn_PullOne", function()
        local gacha = Shared.Gacha(self)
        if gacha and gacha:Pull(S.CurrentPool, 1) then
            gacha:PresentNextResult()
            RefreshPool(self)
        end
    end)

    Shared.Bind(self, "Btn_PullTen", function()
        local gacha = Shared.Gacha(self)
        if gacha and gacha:Pull(S.CurrentPool, 10) then
            gacha:PresentNextResult()
            RefreshPool(self)
        end
    end)

    for _, entry in ipairs({
        { Button = "Btn_NavHud",   Page = "XunDaoHud" },
        { Button = "Btn_NavGacha", Page = "XunDaoGacha" },
        { Button = "Btn_NavEquip", Page = "XunDaoEquip" },
        { Button = "Btn_NavSkill", Page = "XunDaoSkill" },
        { Button = "Btn_NavArt",   Page = "XunDaoArt" },
        { Button = "Btn_NavPet",   Page = "XunDaoPet" },
    }) do
        Shared.Bind(self, entry.Button, function()
            Shared.ShowPage(self, entry.Page)
        end)
    end
end

function M:Construct()
    Bind(self)
    RefreshPool(self)
end

function M:Destruct()
    S.bBound = false
end

return M
