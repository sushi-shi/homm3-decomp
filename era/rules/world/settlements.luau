--!strict
-- The dwellings of the neutral town, which take the place of the Conflux.
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local Policy = require("./roster_policy")

local U, D = C.creature, C.dwelling

-- Each line pairs the neutral dwelling and its upgrade with the old
-- Conflux dwelling. An elemental altar also counts as an old dwelling.
local lines = {
    {basic = U.halfling, elite = U.rogue, dwelling = D.halfling, upgraded = D.rogue,
        original = U.pixie, improved = U.sprite, site = D.pixie, altar = D.none},
    {basic = U.boar, elite = U.nomad, dwelling = D.boar, upgraded = D.nomad,
        original = U.airElemental, improved = U.stormElemental, site = D.airElemental2, altar = D.airElemental},
    {basic = U.fireMessenger, elite = U.airMessenger, dwelling = D.fireElemental, upgraded = D.airElemental,
        original = U.waterElemental, improved = U.iceElemental, site = D.waterElemental2, altar = D.waterElemental},
    {basic = U.werewolf, elite = U.troll, dwelling = D.werewolf, upgraded = D.troll,
        original = U.fireElemental, improved = U.energyElemental, site = D.fireElemental2, altar = D.fireElemental},
    {basic = U.sorceress, elite = U.enchanter, dwelling = D.sorceress, upgraded = D.enchanter,
        original = U.earthElemental, improved = U.magmaElemental, site = D.earthElemental2, altar = D.earthElemental},
    {basic = U.hellSteed, elite = U.nightmare, dwelling = D.hellSteed, upgraded = D.nightmare,
        original = U.psychicElemental, improved = U.magicElemental, site = D.psychicElemental, altar = D.none},
    {basic = U.gorynych, elite = U.rustDragon, dwelling = D.gorynych, upgraded = D.rustDragon,
        original = U.firebird, improved = U.phoenix, site = D.firebird, altar = D.none},
}

-- A dwelling of the old towns becomes one of the neutral town, and the other
-- way round. True if it did.
local function convert(home: W.Object): boolean
    if not Policy.neutralTown() then return false end
    local site = home.variant
    for _, line in ipairs(lines) do
        local forward = site == line.site or site == line.altar
        -- Messenger dwellings reuse old altars, so they only convert forward.
        if not forward and (line.basic == U.fireMessenger or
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
