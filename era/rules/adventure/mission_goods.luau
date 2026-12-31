--!strict
local C = require("../api/catalog")
local W = require("../api/world")

local function dailyProduction(resource: C.Resource): number
    if resource == C.resource.gold then return 1000 end
    if resource == C.resource.wood or resource == C.resource.ore then return 2 end
    return 1
end

-- The first two resources of all, the four rare ones and gold.
local function endow(player: W.Player, common: number, rare: number, gold: number)
    local R = C.resource
    for _, id in ipairs({R.wood, R.ore}) do player:give(id, common) end
    for _, id in ipairs({R.mercury, R.sulfur, R.crystal, R.gems}) do player:give(id, rare) end
    player:give(R.gold, gold)
end

return table.freeze({endow = endow, dailyProduction = dailyProduction})
