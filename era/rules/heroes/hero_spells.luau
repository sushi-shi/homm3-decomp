--!strict
local C = require("../api/catalog")
local spells = C.spell

local function elemental(id: C.Spell): boolean
    return id >= spells.summonFireElemental and id <= spells.summonAirElemental
end

return table.freeze({id = spells, elemental = elemental})
