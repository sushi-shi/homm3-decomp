--!strict
local C = require("../api/catalog")
local G = require("../api/game")

-- One hero has one Commander and one Henchman, even with multiple profiles.
-- The first enabled profile owns the events and supplies the attribute rules.
local function commanders(): string?
    if G.enabled("commanders") then return "commanders" end
    if G.enabled("enhanced_commanders") then return "enhanced_commanders" end
    if G.enabled("hire_commanders") then return "hire_commanders" end
    if G.enabled("commander_class") then return "commander_class" end
    if G.enabled("officers") then return "officers" end
    return nil
end

local function henchmen(): string?
    if G.enabled("henchman_settings") then return "henchman_settings" end
    if G.enabled("enhanced_henchmen") then return "enhanced_henchmen" end
    if G.enabled("henchmen") then return "henchmen" end
    return nil
end

-- Only army creatures may serve as a Henchman or learn from the Orb.
local function eligible(unit: number): boolean
    local m = C.creature
    return unit >= 0 and unit <= m.dracolich
        and unit ~= m.notUsed1 and unit ~= m.notUsed2 and unit ~= m.notUsed3 and unit ~= m.notUsed4
        and not (unit >= m.catapult and unit <= m.arrowTowers)
        and not (unit >= m.emissaryOfWar and unit <= m.emissaryOfLore)
        and not (unit >= m.paladinA and unit <= m.astralSpiritD)
end

return table.freeze({ commanders = commanders, henchmen = henchmen, eligible = eligible })
