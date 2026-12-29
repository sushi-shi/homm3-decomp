--!strict
local C = require("../api/catalog")
-- Only army creatures may serve as a Henchman or learn from the Orb.
local function eligible(unit: number): boolean
    local m = C.creature
    return unit >= 0 and unit <= m.dracolich
        and unit ~= m.notUsed1 and unit ~= m.notUsed2 and unit ~= m.notUsed3 and unit ~= m.notUsed4
        and not (unit >= m.catapult and unit <= m.arrowTowers)
        and not (unit >= m.emissaryOfWar and unit <= m.emissaryOfLore)
        and not (unit >= m.paladinA and unit <= m.astralSpiritD)
end

return table.freeze({ eligible = eligible })
