--!strict
-- WoG 173. The four messenger offers only apply at a Hill Fort.
local api = require("./api")
local unit = require("./ids").creature
local upgrades: {[number]: number} = {
    [unit.zealot] = unit.warZealot, [unit.archangel] = unit.supremeArchangel,
    [unit.grandElf] = unit.sylvanCentaur, [unit.goldDragon] = unit.diamondDragon,
    [unit.masterGremlin] = unit.santaGremlin, [unit.ironGolem] = unit.goldGolem,
    [unit.goldGolem] = unit.diamondGolem, [unit.titan] = unit.lordOfThunder,
    [unit.archDevil] = unit.hellBaron, [unit.zombie] = unit.mummy,
    [unit.ghostDragon] = unit.bloodDragon, [unit.blackDragon] = unit.darknessDragon,
    [unit.ancientBehemoth] = unit.ghostBehemoth, [unit.chaosHydra] = unit.hellHydra,
    [unit.phoenix] = unit.sacredPhoenix, [unit.sharpshooter] = unit.arcticSharpshooter,
    [unit.arcticSharpshooter] = unit.lavaSharpshooter,
    [unit.lavaSharpshooter] = unit.arcticSharpshooter,
    [unit.sorceress] = unit.enchanter, [unit.enchanter] = unit.sorceress,
    [unit.hellSteed] = unit.nightmare,
}
local fortOnly: {[number]: number} = {
    [unit.stormElemental] = unit.airMessenger,
    [unit.magmaElemental] = unit.earthMessenger,
    [unit.energyElemental] = unit.fireMessenger,
    [unit.iceElemental] = unit.waterMessenger,
}

local function promote(e: api.HillFort, r: api.HillFortResult)
    r.upgrade = upgrades[e.creature] or fortOnly[e.creature] or r.upgrade
end

local function town(e: api.TownUpgrade, r: api.TownUpgradeResult)
    if e.upgradedDwelling and api.profile.wog_universal_upgrades ~= nil then
        r.target = upgrades[e.creature] or r.target
    end
end

return { onHillFort = promote, onTownUpgrade = town }
