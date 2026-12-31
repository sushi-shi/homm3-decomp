--!strict
local C = require("./catalog")
local W = require("./world")

-- How many stages of its mage guild a town has.
local function guildLevel(town: W.Town): number
    local level = 0
    while level < 5 and town:has(C.buildings.guildFor(level + 1)) do level += 1 end
    return level
end

return table.freeze({guildLevel = guildLevel})
