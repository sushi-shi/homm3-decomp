--!strict
-- The dwellings of the neutral town, which take the place of the Conflux.
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local Policy = require("./roster_policy")

local unit = C.creature

-- Each line pairs the neutral dwelling and its upgrade with the old
-- Conflux dwelling. An elemental altar also counts as an old dwelling.
local lines = {
    {basic = unit.halfling, elite = unit.rogue, dwelling = 73, upgraded = 78,
        original = unit.pixie, improved = unit.sprite, site = 59, altar = -1},
    {basic = unit.boar, elite = unit.nomad, dwelling = 75, upgraded = 77,
        original = unit.airElemental, improved = unit.stormElemental, site = 69, altar = 7},
    {basic = unit.fireMessenger, elite = unit.airMessenger, dwelling = 16, upgraded = 7,
        original = unit.waterElemental, improved = unit.iceElemental, site = 72, altar = 47},
    {basic = unit.werewolf, elite = unit.troll, dwelling = 98, upgraded = 79,
        original = unit.fireElemental, improved = unit.energyElemental, site = 71, altar = 16},
    {basic = unit.sorceress, elite = unit.enchanter, dwelling = 97, upgraded = 66,
        original = unit.earthElemental, improved = unit.magmaElemental, site = 70, altar = 13},
    {basic = unit.hellSteed, elite = unit.nightmare, dwelling = 99, upgraded = 92,
        original = unit.psychicElemental, improved = unit.magicElemental, site = 60, altar = -1},
    {basic = unit.gorynych, elite = unit.rustDragon, dwelling = 91, upgraded = 65,
        original = unit.firebird, improved = unit.phoenix, site = 61, altar = -1},
}

-- A dwelling of the old towns becomes one of the neutral town, and the other
-- way round. True if it did.
local function convert(home: W.Object): boolean
    if not Policy.neutralTown() then return false end
    local site = home.variant
    for _, line in ipairs(lines) do
        local forward = site == line.site or site == line.altar
        -- Messenger dwellings reuse old altars, so they only convert forward.
        if not forward and (line.basic == unit.fireMessenger or
            (site ~= line.dwelling and site ~= line.upgraded)) then continue end
        local elite = G.enabled("upgraded_dwellings") and G.roll(0, 9999) < G.measure("chance", 0, {of = "upgraded_dwellings"})
        if forward then
            return home:resettle(if elite then line.upgraded else line.dwelling, if elite then line.elite else line.basic) == true
        end
        return home:resettle(line.site, if elite then line.improved else line.original) == true
    end
    return false
end

return table.freeze({lines = lines, convert = convert})
