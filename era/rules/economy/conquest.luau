--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")

-- Divide the owner's treasury among towns in proportion to hall size.
-- Apply the difficulty penalty before rounding individual resource amounts.
local function capture(e: E.TownClaim, r: E.TownClaimResult)
    if e.former.player < 0 or e.incoming.player < 0 or e.former.player == e.incoming.player then return end
    if e.allied or e.gift or e.recapture or e.tyrant then return end

    local total = 0
    for tier = 1, #e.halls do
        total += tier * e.halls[tier - 1]
    end
    if total < e.hall or e.hall == 0 then return end

    local full = e.hall * 10000
    local share = if e.human then G.measure("reward", full, {rank = e.difficulty, high = full}) else full
    local taken = false
    for id = 0, #e.former.resources - 1 do
        local stock = math.max(0, e.former.resources[id])
        local room = 2147483647 - math.max(0, e.incoming.resources[id])
        local amount = math.min(room, stock * share // (total * 10000))
        r.transfer[id] = amount
        if amount > 0 then taken = true end
    end
    if taken and e.human and e.visible then
        r.message = T.treasury_spoils.captured({town = e.name})
    end
end

local function penalty(q: G.Value): G.Term
    return {op = "scale", n = 10000 - 2000 * math.clamp(q.rank, 0, 4)}
end

local difficulty: G.Rule = {initial = nil, value = penalty}
return table.freeze({capture = capture, difficulty = difficulty})
