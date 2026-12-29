--!strict
--@option 820
-- ERA Scripts 820 by Gamecreator. Additional Hill Fort conversions.
local api = require("./api")
local creature = require("./ids").creature

local upgrades: { [number]: number } = {
    [creature.halberdier] = creature.crusader,
    [creature.marksman] = creature.sharpshooter,
    [creature.crusader] = creature.cavalier,
    [creature.centaurCaptain] = creature.sylvanCentaur,
    [creature.grandElf] = creature.sharpshooter,
    [creature.warUnicorn] = creature.hellSteed,
    [creature.archMage] = creature.enchanter,
    [creature.wraith] = creature.ghost,
    [creature.bloodDragon] = creature.dracolich,
    [creature.dracolich] = creature.bloodDragon,
    [creature.hobgoblin] = creature.boar,
    [creature.gnollMarauder] = creature.werewolf,
    [creature.stormElemental] = creature.airMessenger,
    [creature.magmaElemental] = creature.earthMessenger,
    [creature.energyElemental] = creature.fireMessenger,
    [creature.iceElemental] = creature.waterMessenger,
    [creature.crystalDragon] = creature.azureDragon,
    [creature.faerieDragon] = creature.azureDragon,
    [creature.rustDragon] = creature.azureDragon,
    [creature.rogue] = creature.nomad,
}

local function promote(e: api.HillFort, r: api.HillFortResult)
    if not e.mapSetup and upgrades[e.creature] then r.upgrade = upgrades[e.creature] end
end

return { onHillFort = promote }
