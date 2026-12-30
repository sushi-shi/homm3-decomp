--!strict
-- The buildings of a town by what they are. One that has several stages has a
-- number for each, in the order in which they are built.
local C = require("../api/catalog")
local W = require("../api/world")
local building = C.building

local function mageGuild(id: C.Building): boolean
    return id >= building.mageGuild1 and id <= building.mageGuild5
end
-- The stage of the guild with spells up to a level from 1 to 5.
local function guildFor(level: number): C.Building
    return building.mageGuild1 + level - 1
end
-- How many stages of its guild a town has.
local function guildLevel(town: W.Town): number
    local level = 0
    while level < 5 and town:has(guildFor(level + 1)) do level += 1 end
    return level
end

-- Fort, Citadel and Castle.
local function fortification(id: C.Building): boolean
    return id >= building.fort and id <= building.castle
end
-- From the Village Hall to the Capitol.
local function hall(id: C.Building): boolean
    return id >= building.villageHall and id <= building.capitolHall
end

-- The building of a dwelling on the town's own list, which has the seven plain
-- ones first and then the upgraded ones.
local function dwelling(number: C.TownDwelling): C.Building
    return building.dwelling0 + number
end
local function plainDwelling(id: C.Building): boolean
    return id >= building.dwelling0 and id <= building.dwelling6
end

return table.freeze({
    mageGuild = mageGuild, guildFor = guildFor, guildLevel = guildLevel, fortification = fortification, hall = hall,
    dwelling = dwelling, plainDwelling = plainDwelling,
})
