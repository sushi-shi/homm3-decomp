--!strict
local E = require("../api/events")
local C = require("../api/catalog")
local W = require("../api/world")
local c, resource, trait = C.creature, C.resource, C.trait

-- Absolute changes to base species, before faction replacements,
-- roster modifiers and permanent training.
type Change = {
    hitPoints: number?, attack: number?, defense: number?, speed: number?,
    minDamage: number?, maxDamage: number?, shots: number?,
    growth: number?, low: number?, high: number?, tier: number?, town: number?,
    gold: number?, gems: number?, crystal: number?, mercury: number?, sulfur: number?,
    flying: boolean?, mindImmune: boolean?, wide: boolean?, king: boolean?,
    breath: boolean?, around: boolean?,
}

local changes: {[number]: Change} = {
    [c.lightCrossbowman] = {attack = 7, defense = 4},
    [c.heavyCrossbowman] = {attack = 7, defense = 5},
    [c.griffin] = {maxDamage = 7},
    [c.royalGriffin] = {hitPoints = 30, maxDamage = 7, gold = 275},
    [c.archangel] = {gems = 2},

    [c.dwarf] = {minDamage = 3},
    [c.battleDwarf] = {defense = 8, minDamage = 3},
    [c.grandElf] = {defense = 6},
    [c.silverPegasus] = {attack = 10, gold = 300},
    [c.warUnicorn] = {attack = 16, defense = 15, gold = 1000},
    [c.greenDragon] = {speed = 12, gold = 2500},

    [c.stoneGargoyle] = {hitPoints = 20, defense = 8},
    [c.obsidianGargoyle] = {hitPoints = 20, defense = 10},
    [c.ironGolem] = {defense = 12},
    [c.genie] = {hitPoints = 45, gold = 600},
    [c.caliph] = {hitPoints = 50, attack = 13, defense = 13, gold = 750},
    [c.lesserTitan] = {hitPoints = 200, speed = 8, gold = 2500},

    [c.imp] = {flying = true},
    [c.familiar] = {flying = true},
    [c.gog] = {hitPoints = 15, speed = 6},
    [c.magog] = {hitPoints = 15, speed = 8},
    [c.cerberus] = {minDamage = 4},
    [c.dualHornedDemon] = {attack = 12, defense = 12, gold = 300},
    [c.pitFiend] = {minDamage = 8, maxDamage = 14},
    [c.pitFoe] = {hitPoints = 50, attack = 14, defense = 14, minDamage = 8, maxDamage = 14},
    [c.devil] = {hitPoints = 175},
    [c.archDevil] = {hitPoints = 225},

    [c.zombieLord] = {attack = 6, defense = 6},
    [c.wight] = {hitPoints = 20},
    [c.wraith] = {hitPoints = 20, attack = 8, defense = 8, gold = 250},
    [c.boneDragon] = {defense = 20, gold = 2000},
    [c.ghostDragon] = {attack = 22, defense = 20, gold = 3500},

    [c.harpy] = {hitPoints = 15},
    [c.harpyHag] = {hitPoints = 15},
    [c.beholder] = {gold = 275},
    [c.evilEye] = {gold = 300},
    [c.medusa] = {hitPoints = 30, shots = 6, gold = 350},
    [c.medusaQueen] = {hitPoints = 35, shots = 12, gold = 400},
    [c.manticore] = {maxDamage = 22, speed = 8},
    [c.scorpicore] = {hitPoints = 90, defense = 16, maxDamage = 22, gold = 1100},
    [c.redDragon] = {hitPoints = 200, gold = 2700},

    [c.goblinWolfRider] = {hitPoints = 12},
    [c.hobgoblinWolfRider] = {hitPoints = 12, gold = 150},
    [c.orcChieftain] = {attack = 9, defense = 6, gold = 200},
    [c.thunderbird] = {hitPoints = 75, gold = 850},
    [c.cyclopsLord] = {hitPoints = 80},
    [c.youngBehemoth] = {attack = 16, defense = 18, gold = 2000},
    [c.ancientBehemoth] = {attack = 18, defense = 22, gold = 4000},

    [c.gnollMarauder] = {hitPoints = 7},
    [c.primitiveLizardman] = {hitPoints = 15},
    [c.basilisk] = {hitPoints = 40, gold = 350},
    [c.greaterBasilisk] = {hitPoints = 50, gold = 425},
    [c.wyvern] = {hitPoints = 75},
    [c.wyvernMonarch] = {hitPoints = 90, gold = 1200},

    [c.airElemental] = {flying = true},
    [c.earthElemental] = {maxDamage = 10},
    [c.fireElemental] = {minDamage = 5, maxDamage = 8},
    [c.waterElemental] = {minDamage = 4, maxDamage = 6},
    [c.psychicElemental] = {speed = 5, gold = 900, flying = true},
    [c.magicElemental] = {hitPoints = 90, speed = 6, gold = 1300, flying = true},
    [c.iceElemental] = {defense = 12, minDamage = 4, maxDamage = 6, gold = 350},
    [c.magmaElemental] = {attack = 12, defense = 12, gold = 450},
    [c.stormElemental] = {attack = 10, defense = 10, gold = 300, flying = true},
    [c.energyElemental] = {minDamage = 5, maxDamage = 8},
    [c.firebird] = {growth = 1, gold = 2000},
    [c.phoenix] = {defense = 21, speed = 20, growth = 1, gold = 3000},

    [c.faerieDragon] = {attack = 26, defense = 26, minDamage = 40, maxDamage = 60, gold = 12000},
    [c.rustDragon] = {maxDamage = 75},
    [c.enchanter] = {maxDamage = 16},
    [c.sharpshooter] = {low = 10, high = 16, town = C.faction.rampart},
    [c.peasant] = {hitPoints = 2},
    [c.boar] = {hitPoints = 25, attack = 7, defense = 7, minDamage = 3, maxDamage = 7, gold = 200, tier = 2, town = C.faction.stronghold},
    [c.mummy] = {hitPoints = 40, attack = 8, defense = 10, minDamage = 5, maxDamage = 10, tier = 3, town = C.faction.necropolis},
    [c.nomad] = {attack = 10, minDamage = 4, speed = 8, gold = 250},
    [c.rogue] = {hitPoints = 15, gold = 125},
    [c.troll] = {gold = 550, town = C.faction.fortress},

    [c.supremeArchangel] = {speed = 19, gold = 20000, gems = 15, mindImmune = true},
    [c.diamondDragon] = {attack = 37, defense = 37, speed = 17, gold = 16000, crystal = 15},
    [c.lordOfThunder] = {attack = 34, defense = 34, gold = 20000, gems = 15},
    [c.hellBaron] = {hitPoints = 450, attack = 36, defense = 38, speed = 18, gold = 18000, mercury = 15},
    [c.bloodDragon] = {minDamage = 50, attack = 32, defense = 38, speed = 15, gold = 14000, mercury = 10},
    [c.darknessDragon] = {attack = 35, defense = 35, speed = 16, gold = 16000, sulfur = 15},
    [c.ghostBehemoth] = {attack = 26, defense = 32, speed = 10, gold = 16000, crystal = 10, flying = false},
    [c.hellHydra] = {attack = 28, defense = 30, minDamage = 40, maxDamage = 70, speed = 8, gold = 14000, sulfur = 10},
    [c.sacredPhoenix] = {attack = 33, defense = 33, gold = 10000, mercury = 10},

    [c.ghost] = {hitPoints = 10, attack = 6, defense = 6, minDamage = 2, maxDamage = 4, gold = 350, town = C.faction.necropolis},
    [c.fireMessenger] = {hitPoints = 80, attack = 16, defense = 11, minDamage = 15, maxDamage = 25, speed = 7, town = C.faction.conflux},
    [c.earthMessenger] = {hitPoints = 100, attack = 12, defense = 18, minDamage = 10, maxDamage = 18, town = C.faction.conflux},
    [c.airMessenger] = {hitPoints = 70, attack = 15, defense = 13, minDamage = 8, maxDamage = 28, speed = 8, town = C.faction.conflux},
    [c.waterMessenger] = {hitPoints = 90, attack = 14, defense = 15, minDamage = 12, maxDamage = 20, speed = 6, town = C.faction.conflux},
    [c.gorynych] = {speed = 10, wide = true, flying = true, king = true, breath = false, around = false, mindImmune = false},
    [c.warZealot] = {gold = 700, town = C.faction.castle},
    [c.arcticSharpshooter] = {hitPoints = 30, defense = 15, minDamage = 10, maxDamage = 16, shots = 24,
        tier = 4, town = C.faction.tower, gold = 750, mindImmune = true},
    [c.lavaSharpshooter] = {hitPoints = 25, attack = 16, defense = 12, maxDamage = 12, shots = 12,
        tier = 4, town = C.faction.dungeon, gold = 750},
    [c.nightmare] = {attack = 18, defense = 16, minDamage = 20, maxDamage = 25, town = C.faction.inferno},
    [c.sylvanCentaur] = {hitPoints = 20, defense = 7, gold = 300},
    [c.sorceress] = {maxDamage = 13},
}

local function rewrite(creature: W.Creature, change: Change)
    if change.hitPoints then creature.health = change.hitPoints end
    if change.attack then creature.attack = change.attack end
    if change.defense then creature.defense = change.defense end
    if change.speed then creature.speed = change.speed end
    if change.minDamage then creature.minDamage = change.minDamage end
    if change.maxDamage then creature.maxDamage = change.maxDamage end
    if change.shots then creature.shots = change.shots end
    if change.growth then creature.growth = change.growth end
    if change.low then creature.bandLow = change.low end
    if change.high then creature.bandHigh = change.high end
    if change.tier then creature.tier = change.tier + 1 end
    if change.town then creature.faction = change.town end
    if change.gold then creature:setCost(resource.gold, change.gold) end
    if change.gems then creature:setCost(resource.gems, change.gems) end
    if change.crystal then creature:setCost(resource.crystal, change.crystal) end
    if change.mercury then creature:setCost(resource.mercury, change.mercury) end
    if change.sulfur then creature:setCost(resource.sulfur, change.sulfur) end
    if change.flying ~= nil then creature:grant(trait.flyingArmy, change.flying) end
    if change.mindImmune ~= nil then creature:grant(trait.immuneToMindSpells, change.mindImmune) end
    if change.wide ~= nil then creature:grant(trait.doubleWide, change.wide) end
    if change.king ~= nil then creature:grant(trait.king1, change.king) end
    if change.breath ~= nil then creature:grant(trait.hasExtendedAttack, change.breath) end
    if change.around ~= nil then creature:grant(trait.multiHeaded, change.around) end
end

local function stats(_: E.Configuring, _r: E.ConfiguringResult)
    for id = c.first, c.dracolich do
        local creature, change = W.game:creature(id), changes[id]
        if creature and change then rewrite(creature, change) end
    end
end

return table.freeze({stats = stats})
