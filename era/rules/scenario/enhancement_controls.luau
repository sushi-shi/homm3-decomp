--!strict
local C = require("../api/catalog")

local function guildLimit(faction: C.Faction): number
    if faction == 0 then return 4 end -- Castle
    if faction == 6 or faction == 7 then return 3 end -- Stronghold and Fortress
    return 5
end

return table.freeze({
    guildLimit = guildLimit,
})
