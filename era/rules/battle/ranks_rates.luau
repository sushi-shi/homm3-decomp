--!strict
local G = require("../api/game")

-- The base is the number of different surviving stacks in the formation.
local function candidates(q: G.Value): G.Term
    return {op = "cap", n = q.rank}
end

-- Each selected stack makes its own Luck roll.
local function chance(q: G.Value): G.Term
    return {op = "add", n = 1000 * q.rank}
end

local stacks: G.Rule = {initial = nil, value = candidates}
local fortune: G.Rule = {initial = nil, value = chance}
return table.freeze({stacks = stacks, fortune = fortune})
