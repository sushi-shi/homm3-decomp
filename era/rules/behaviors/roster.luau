--!strict
local G = require("../api/game")

-- Roster rank is the creature's one-based tier. Apply this multiplier
-- after any changes to base health, rounding only the final value.
local function endurance(q: G.Value): G.Term
    return {op = "scale", n = (17 - q.rank) * 1000}
end

-- Preserve the original cut to whole thirds or sixths of base health.
local function spectral(divisor: number): G.Rule
    local function fragile(q: G.Value): G.Term
        local kept = (q.base // divisor) * (divisor - 1)
        return {op = "add", n = kept - q.base}
    end
    return {initial = nil, value = fragile}
end

local stamina: G.Rule = {initial = nil, value = endurance}
return table.freeze({endurance = stamina, wight = spectral(3), wraith = spectral(6)})
