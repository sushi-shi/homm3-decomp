--!strict
local E = require("../api/events")
local C = require("../api/catalog")
local unit, spell = C.creature, C.spell

-- Age, Blind and Stone Gaze each use the normal comparison against 20
-- with a forty-sided die. The armor loss from acid needs no draw.
local function contact(id: number, attack: E.StrikeSpell)
    if id == unit.hellHydra then
        attack.spell = spell.acidBreath
        attack.armored = true
        return
    elseif id == unit.bloodDragon then
        attack.living = true
        attack.spell = spell.age
    elseif id == unit.diamondDragon then
        attack.preventReply = true
        attack.spell = spell.blind
    elseif id == unit.hellBaron then
        attack.preventReply = true
        attack.spell = spell.stoneGaze
    else
        return
    end
    attack.die = 40
    attack.threshold = 20
end

local function aftermath(id: number, attack: E.StrikeReward)
    attack.ignoreClones = true
    if id == unit.ghost then
        attack.kind = "grow"
        attack.growth = 1
    elseif id == unit.bloodDragon then
        attack.kind = "drain"
        attack.die = 100
        attack.threshold = 40
    elseif id == unit.nightmare then
        attack.kind = "stare"
    elseif id == unit.lordOfThunder or id == unit.hellHydra then
        -- A guaranteed hit still advances the battle's random stream.
        attack.kind = if id == unit.lordOfThunder then "lightning" else "acid"
        attack.die = 19
        attack.threshold = 20
    end
end

local function creature(e: E.Creature, r: E.CreatureResult)
    local combat = r.combat
    local id = e.id
    combat.critical = "total"
    combat.luck = "total"
    combat.shareLuck = true
    combat.independentLuck = true
    combat.badLuckRoll = 12
    combat.badLuckPenalty = 50
    combat.hourglass = "positive"
    combat.ammoPerShot = true
    combat.survivorsOnly = true
    combat.minimumHit = 1
    combat.scanArmy = true
    combat.flyingChargePenalty = true
    combat.doubleMelee = id >= unit.paladinA and id <= unit.astralSpiritD
    combat.rage = if id == unit.werewolf then "retainMelee" else "existing"

    local emissary = id >= unit.emissaryOfWar and id <= unit.emissaryOfLore
    combat.teleport = emissary or id == unit.hellBaron
    combat.deniesGrowth = emissary or id == unit.ghost
    if id == unit.diamondDragon or id == unit.darknessDragon then combat.elementalGuard = 50 end
    if id == unit.supremeArchangel then
        combat.caster.resurrection = 100
    elseif id == unit.santaGremlin then
        combat.caster.spell = spell.iceBolt
        combat.caster.rank = 0
        combat.caster.powerDivisor = 2
    end
    contact(id, combat.contact)
    aftermath(id, combat.after)
end

return table.freeze({creature = creature})
