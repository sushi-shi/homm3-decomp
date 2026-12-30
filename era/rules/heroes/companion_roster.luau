--!strict
local C = require("../api/catalog")

-- What became of a Commander or a Henchman in the last battle.
export type Outcome = number
local outcome = table.freeze({none = 0, stood = 1, fell = 2})

-- Only army creatures may serve as a Henchman or learn from the Orb.
local function eligible(unit: C.Creature): boolean
    local m = C.creature
    return unit >= m.first and unit <= m.dracolich
        and unit ~= m.notUsed1 and unit ~= m.notUsed2 and unit ~= m.notUsed3 and unit ~= m.notUsed4
        and not (unit >= m.catapult and unit <= m.arrowTower)
        and not (unit >= m.emissaryOfWar and unit <= m.emissaryOfLore)
        and not (unit >= m.paladinA and unit <= m.astralSpiritD)
end

return table.freeze({ outcome = outcome, eligible = eligible })
