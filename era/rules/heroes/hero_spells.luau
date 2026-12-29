--!strict
local spells = require("../api/catalog").spell

local function elemental(id: number): boolean
    return id >= spells.summonFire and id <= spells.summonAir
end

return table.freeze({id = spells, elemental = elemental})
