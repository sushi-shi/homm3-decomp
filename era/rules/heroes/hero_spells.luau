--!strict
local spells = require("../api/catalog").spell

local function elemental(id: number): boolean
    return id >= spells.summonFireElemental and id <= spells.summonAirElemental
end

return table.freeze({id = spells, elemental = elemental})
