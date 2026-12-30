--!strict
local C = require("../api/catalog")

local function guildLimit(faction: C.Faction): number
    if faction == C.faction.castle then return 4 end
    if faction == C.faction.stronghold or faction == C.faction.fortress then return 3 end
    return 5
end

return table.freeze({
    guildLimit = guildLimit,
})
