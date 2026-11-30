local M = {}

local ZHANXIAN_BASE_MULT_BPS = 15000
local ZHANXIAN_EXECUTE_BONUS_BPS = 10000
local ZHANXIAN_MAX_MULT_BPS = 25000
local ZHANXIAN_BURN_BUFF_ID = 9201
local ZHANXIAN_BURN_TAG_NAME = "Battle.State.Burn"
local ZHANXIAN_BURN_MULT_BPS = 3000
local ZHANXIAN_BURN_ROUNDS = 2
local ZHANXIAN_BURN_MAX_STACKS = 3

--打击帧结算: 基于已损失生命比例放大剑诀伤害, 命中时附加2回合灼烧DoT
function M:OnHitFrame(ga)
    if not ga then
        return false
    end

    local hpRatio = math.max(0.0, math.min(1.0, ga:GetOwnerHpRatio() or 1.0))
    local lostRatio = 1.0 - hpRatio
    local multBps = math.min(
        ZHANXIAN_MAX_MULT_BPS,
        math.floor(ZHANXIAN_BASE_MULT_BPS + lostRatio * ZHANXIAN_EXECUTE_BONUS_BPS)
    )

    local hit = ga:DealCustomDamageToTarget(multBps, true, false)
    if hit then
        ga:ApplyTurnDotToTarget(
            ZHANXIAN_BURN_BUFF_ID,
            ZHANXIAN_BURN_TAG_NAME,
            ZHANXIAN_BURN_MULT_BPS,
            ZHANXIAN_BURN_ROUNDS,
            ZHANXIAN_BURN_MAX_STACKS
        )
    end
    return true
end

return M
