--!strict
--@library
local api = require("./api")

-- A fixed contribution shifts both ends of the displayed range. Leave
-- any part due for a reroll attached to the rule that supplied it.
local function add(e: api.BattleAction, r: api.BattleActionResult, amount: number)
    local prior, nextHeal = e.treatment, r.treatment
    nextHeal.power = prior.power + amount
    nextHeal.low, nextHeal.high = prior.low + amount, prior.high + amount
    nextHeal.reroll, nextHeal.machines = prior.reroll, prior.machines
    r.prepare = true
end

return { add = add }
