--!strict
local E = require("../api/events")
local C = require("../api/catalog")
local N = require("../api/numbers")
local A = require("./career_basics")
local Skills = require("./career_skills")
local Records = require("./class_records")
local role, spells = Records.role, C.spell

-- The classes that a player has to discover, as bits.
export type Secret = number
local secret = table.freeze({fireMage = 1, ancient = 2})

-- The first nine paths lead to variants ten and twenty places later.
-- The two empty positions keep those IDs stable through promotion.
local names: {[Records.Role]: string} = {
    [0] = "Recruit", "Fighter", "Ranger", "Defender", "Caster", "Supporter", "Leader", "Scout", "Undead", "Fire Mage",
    "", "Dragonslayer", "Sniper", "Retaliator", "Arch Mage", "Constructor", "King", "Prospector", "Lich", "Vampire",
    "", "Paladin", "Marksman", "Avenger", "Warden", "Arcanist", "General", "Lancer", "Necromant", "Ancient",
}
local abilities: {[Records.Role]: string} = {
    [role.none] = "Choose a class after defeating a stack.",
    [role.fighter] = "Extra melee strike at mastery.",
    [role.ranger] = "Shoots. Extra ranged strike at mastery.",
    [role.defender] = "Cripples attackers at mastery.",
    [role.caster] = "One more spell cast.",
    [role.supporter] = "Strengthens the commander's passive.",
    [role.leader] = "Its aura strengthens troops beside it.",
    [role.scout] = "Dodges attacks based on speed.",
    [role.undead] = "Can rise once after death.",
    [role.fireMage] = "Attacks with Fireball.",
    [role.notUsed1] = "",
    [role.dragonslayer] = "Strikes harder against seventh-tier troops.",
    [role.sniper] = "Shoots for a share of the target's health.",
    [role.retaliator] = "Counterattacks grow with each credit.",
    [role.archMage] = "Choose an offensive spell.",
    [role.constructor] = "Deploys machines in battle.",
    [role.king] = "Leadership earns career points.",
    [role.prospector] = "Can collect resources with attacks.",
    [role.lich] = "Shoots. Its shots spread a Death Cloud.",
    [role.vampire] = "Drains life from actual damage.",
    [role.notUsed2] = "",
    [role.paladin] = "Deals extra damage to undead.",
    [role.marksman] = "Shoots additional targets.",
    [role.avenger] = "Takes less damage while surrounded.",
    [role.warden] = "Choose a support spell.",
    [role.arcanist] = "Learns a second passive.",
    [role.general] = "Can frighten nearby enemies.",
    [role.lancer] = "Gains damage for distance moved.",
    [role.necromant] = "Raises undead with attacks.",
    [role.ancient] = "Inherits a former ability and improves a trait with each kill.",
}
-- The same with the numbers, for the window of a class: what it can do, what
-- each credit adds, and what comes with mastery.
local details: {[Records.Role]: string} = {
    [role.none] = abilities[role.none],
    [role.fighter] = "Fights in close combat.\nEach credit: +0.75% damage.\nMastery: 33% chance of another strike in close combat.",
    [role.ranger] = "Can shoot.\nEach credit: +0.5% attack.\nMastery: 33% chance of another shot.",
    [role.defender] = "Each credit: +0.5% defense and +0.25% health.\nMastery: a blow has a 50% chance to lower the target's attack and speed for the battle.",
    [role.caster] = "Casts one more spell.\nEach credit: +2% spell power, and +1% with each level.\nMastery: critical spells are 15% more likely, for the hero too.",
    [role.supporter] = "Each credit: +0.5% spell power and +1% of the passive ability.\nMastery: +20% of the passive ability and 10 magic strength for the hero.",
    [role.leader] = "Aura of Command: troops beside the Commander have 4 attack, 4 defense and 2 speed more.\nEach credit: +1% of the aura.\nMastery: the aura reaches one hex further.",
    [role.scout] = "Dodges attacks. The faster, the more often.\nEach credit: +0.5% speed.\nMastery: one more strike.",
    [role.undead] = "Partly undead, with less health. Morale, mind spells, Bless and Curse do nothing, and Animate Dead raises it.\nEach credit: +1% health.\nMastery: rises once in a battle with a quarter of its health.",
    [role.fireMage] = "Strikes with a Fireball that spares friends and ignores resistance. Cannot shoot. An attack has a 33% chance to earn a credit.\nEach credit: +2% spell power and +0.5% health.\nMastery: strikes with an Inferno.",
    [role.notUsed1] = "",
    [role.dragonslayer] = "Under the spell Slayer. 25% chance of another strike.\nEach credit: +2% damage against troops of the seventh tier.\nMastery: takes half the damage from them.",
    [role.sniper] = "Can shoot, once in each round. A hit adds 7% of the target's whole health, and 1% more for every 7 credits.\nMastery: shoots at close range too.",
    [role.retaliator] = "Each credit: +0.25% defense, +0.2% health and +1% damage of a retaliation.\nMastery: 50% chance to retaliate twice.",
    [role.archMage] = "Casts one more spell and can buy spells of attack. More credits open more of them.\nEach credit and each level: +1% spell power.\nMastery: critical spells are 10% more likely, for the hero too.",
    [role.constructor] = "Deploys a war machine on its turn, and another one for every 40 credits.\nEach credit: +0.5% of the passive ability and of spell power.\nMastery: better machines.",
    [role.king] = "Brings the hero a class point of each kind for every 25 credits.\nMastery: acts twice in a round and knows no morale.",
    [role.prospector] = "Strikes once more, and a hit can bring a resource.\nEach credit: +1% of the resources.\nMastery: another strike and more resources.",
    [role.lich] = "Partly undead, with less health. Can shoot, and its shots spread a Death Cloud.\nEach credit: +0.25% health and +1% damage of the cloud.\nMastery: a Power Lich with 20% more of everything.",
    [role.vampire] = "Partly undead, with less health. Heals by 25% of the damage that it deals in close combat.\nEach credit: +0.5% attack and +0.25% health.\nMastery: a Vampire Lord with 20% more of everything.",
    [role.notUsed2] = "",
    [role.paladin] = "25% chance of another strike.\nEach credit: +2% damage against the undead and all that does not live.\nMastery: under Bless and Prayer.",
    [role.marksman] = "Can shoot, and shoots at one more target for every 50 credits.\nMastery: at yet another one.",
    [role.avenger] = "Takes the damage of friends beside it, 1% less for every 4 credits.\nEach credit: +0.25% defense and +0.2% health.\nMastery: survives this once in a battle.",
    [role.warden] = "Casts one more spell and can buy spells of support. More credits open more of them.\nEach credit and each level: +1% spell power.\nMastery: 15 magic strength for the hero.",
    [role.arcanist] = "Has the passive ability of a second Commander, each at half its strength.\nEach credit: +1% of the passive ability and +0.5% spell power.",
    [role.general] = "Aura of fear: with an order of its own it can make enemies beside it lose their turn. Every 10 credits make it 1% more likely.\nMastery: when it kills an enemy's Commander, the army has 4 attack, 4 defense and 1 speed more.",
    [role.lancer] = "Each hex that it moves adds 1% to its damage for the battle, and more for every 50 credits.\nMastery: one more strike.",
    [role.necromant] = "Partly undead, with less health. Its attacks raise undead who fight at its side.\nEach credit: +0.25% health and more of the undead.\nMastery: an Elder Necromant with 20% more of everything, who raises better ones.",
    [role.ancient] = "Has no limit of credits and keeps the mastery of its former class.\nEach credit: +2% of a trait that is drawn.\nAbove 100 credits: +4%.",
}
local passives: {[Records.Passive]: string} = {
    [Records.passive.experience] = "Paladin - experience",
    [Records.passive.tentHealing] = "Hierophant - tent healing",
    [Records.passive.mana] = "Temple Guardian - mana",
    [Records.passive.charm] = "Succubus - charm",
    [Records.passive.skeletons] = "Soul Eater - skeletons",
    [Records.passive.gold] = "Brute - gold",
    [Records.passive.ballista] = "Ogre Leader - ballista",
    [Records.passive.attackAndDefense] = "Shaman - attack and defense",
    [Records.passive.weakenEnemies] = "Astral Spirit - weaken enemies",
}

local factionSpell: {[C.Faction]: C.Spell} = {
    [0] = spells.cure, spells.shield, spells.lightningBolt, spells.fireball, spells.animateDead,
    spells.magicArrow, spells.bloodlust, spells.haste, spells.summonAirElemental
}
local schools: {[Records.Role]: {C.Spell}} = {
    [role.archMage] = {
        spells.landMine, spells.fireWall, spells.magicArrow, spells.iceBolt, spells.lightningBolt, spells.implosion,
        spells.chainLightning, spells.frostRing, spells.fireball, spells.inferno,
        spells.meteorShower, spells.deathRipple, spells.destroyUndead, spells.armageddon
    },
    [role.warden] = {
        spells.shield, spells.airShield, spells.fireShield, spells.dispel, spells.resurrection, spells.animateDead,
        spells.prayer, spells.haste, spells.slow, spells.berserk, spells.hypnotize, spells.blind,
        spells.clone, spells.summonFireElemental
    },
}

local function canStudy(path: Records.Role, spell: C.Spell): boolean
    local school = schools[path]
    return school ~= nil and A.oneOf(spell, school)
end

-- Attack, defense, damage, HP, speed, spell, passive and aura are percentages.
-- The last three columns are flat speed, resistance and spell protection.
local function traits(path: Records.Role, credits: number, level: number, master: boolean): {[Records.Trait]: number}
    local half = credits // 2
    local quarter = credits // 4
    local fifth = credits // 5
    if path == role.fighter then return {[0] = 100, 70, 120 + quarter * 3, 90, 100, 60, 60, 50, -1, 0, 5} end
    if path == role.dragonslayer then return {[0] = 100, 70, 150, 90, 90, 70, 70, 60, -1, 10, 15} end
    if path == role.paladin then return {[0] = 100, 80, 140, 100, 85, 80, 50, 70, -1, 15, 10} end

    if path == role.ranger then return {[0] = 120 + half, 75, 100, 90, 100, 75, 75, 50, -1, 0, 5} end
    if path == role.sniper then return {[0] = 145, 70, 110, 80, 90, 60, 75, 50, 1, 5, 10} end
    if path == role.marksman then return {[0] = 135, 80, 65, 80, 90, 60, 75, 50, 0, 5, 10} end

    if path == role.defender then return {[0] = 85, 120 + half, 80, 110 + quarter, 90, 75, 90, 50, 1, 10, 20} end
    if path == role.retaliator then return {[0] = 90, 130 + quarter, 80, 110 + fifth, 90, 90, 90, 60, 1, 10, 20} end
    if path == role.avenger then return {[0] = 80, 140 + quarter, 80, 120 + fifth, 90, 90, 90, 60, 1, 10, 20} end

    if path == role.caster then return {[0] = 75, 85, 75, 90, 80, 119 + 2 * credits + level, 110, 50, 0, 20, 20} end
    if path == role.archMage then return {[0] = 80, 90, 80, 90, 80, 139 + credits + level, 110, 60, 1, 20, 20} end
    if path == role.warden then return {[0] = 80, 90, 80, 100, 100, 139 + credits + level, 110, 60, 1, 20, 20} end

    if path == role.supporter then
        local passive = 120 + credits + (if master then 20 else 0)
        return {[0] = 75, 110, 75, 100, 110, 100 + half, passive, 60, 1, 10, 10}
    end
    if path == role.constructor then return {[0] = 80, 115, 80, 100, 100, 100 + half, 140 + half, 70, 1, 15, 15} end
    if path == role.arcanist then return {[0] = 80, 100, 80, 110, 100, 100 + half, 120 + credits, 70, 0, 15, 15} end

    if path == role.leader then return {[0] = 90, 90, 90, 110, 90, 100, 110, 120 + credits, 1, 10, 10} end
    if path == role.king then return {[0] = 80, 90, 80, 110, 90, 80, 80, 140, 0, 15, 15} end
    if path == role.general then return {[0] = 90, 100, 80, 110, 90, 100, 100, 140, 1, 15, 15} end

    if path == role.scout then return {[0] = 75, 80, 75, 90, 110 + half, 85, 100, 50, 2, 10, 10} end
    if path == role.prospector then return {[0] = 60, 100, 60, 100, 130, 90, 85, 60, 1, 15, 15} end
    if path == role.lancer then return {[0] = 80, 90, 80, 90, 130, 80, 85, 60, 1, 15, 15} end

    if path == role.undead then return {[0] = 90, 85, 100, 66 + credits, 90, 90, 80, 50, 1, 5, 0} end
    if path == role.lich then return {[0] = 90, 90, 100, 80 + quarter, 100, 90, 100, 60, 1, 20, 5} end
    if path == role.necromant then return {[0] = 90, 90, 90, 85 + quarter, 90, 90, 100, 60, 1, 20, 5} end
    if path == role.vampire then return {[0] = 90 + half, 90, 90, 75 + quarter, 90, 90, 80, 60, 1, 20, 5} end

    if path == role.fireMage then return {[0] = 1, 80, 1, 90 + half, 100, 110 + 2 * credits, 120, 100, 1, 10, 25} end
    if path == role.ancient then return {[0] = 100, 100, 100, 100, 100, 100, 100, 100, 0, 10, 10} end
    return {[0] = 100, 100, 100, 100, 100, 100, 100, 100, 0, 0, 5}
end

local function shoots(path: Records.Role): boolean
    return A.oneOf(path, {role.ranger, role.sniper, role.marksman, role.lich})
end

local function passive(o: Records.Officer, faction: Records.Passive): boolean
    -- An Arcanist's second passive can help a tent even when the officer
    -- is absent from the battlefield.
    return (not o.reserve and o.faction == faction) or N.has(o.second, faction)
end

local function dodge(speed: number): number
    if speed >= 100 then return 75 end
    if speed > 80 then return 60 end
    if speed > 65 then return 55 end
    return math.min(50, speed)
end

local function creditCap(h: {read commander: Records.Role, read hero: C.Hero}, npc: E.Commander): number
    if h.commander == role.ancient then return 9999 end
    local cap = (if h.hero == C.hero.pasis then 4 else 3) * (npc.level + 1) + 17
    for i = 0, #npc.equipment - 1 do
        if npc.equipment[i] == C.item.helmOfImmortality then cap += 30 end
    end
    return math.min(cap, 9999)
end

-- The nine classes that an officer can begin with, from Fighter to Fire Mage.
local function firstClass(path: Records.Role): boolean
    return path >= role.fighter and path <= role.fireMage
end
-- The three classes that an Undead can become.
local function wasUndead(path: Records.Role): boolean
    return path == role.lich or path == role.vampire or path == role.necromant
end
-- The officers whose stack counts as undead. That of a Vampire does not.
local function undeadTroops(path: Records.Role): boolean
    return path == role.undead or path == role.lich or path == role.necromant
end
-- An Ancient keeps the ability of the class that it had before.
local function inherits(o: Records.Officer): boolean
    return o.inherited > role.none and o.inherited < role.ancient
end

local function promotionFrom(path: Records.Role, target: Records.Role, unlock: number): boolean
    if target == role.ancient then return bit32.btest(unlock, secret.ancient) end
    if not firstClass(path) or path == role.fireMage then return false end
    return target == path + 10 or target == path + 20 or (path == role.undead and target == role.vampire)
end

local stats: {[Records.Trait]: string} = {[0] = "Attack", "Defense", "Damage", "Health", "Speed", "Spell", "Passive", "Aura"}
local function numbers(values: {[Records.Trait]: number}, first: Records.Trait): string
    local text = ""
    for i = first, first + 3 do
        text ..= stats[i] .. " " .. tostring(values[i]) .. "%\n"
    end
    return text
end

-- Magic skill already supplies the commander's resistance on this panel.
local magic: {[C.Mastery]: number} = {[0] = 0, 10, 15, 20, 30, 40}
local function protection(o: Records.Officer, resistance: C.Mastery): number
    return math.clamp(o.golem + magic[o.magic] + Skills.rankValue(C.skill.resistance, resistance), 0, 100)
end

local function spellEffect(spell: C.Spell, power: number): number
    if spell == spells.shield or spell == spells.airShield then return math.clamp(100 - power // 5, 20, 80) end
    if spell == spells.fireShield then return math.clamp(power // 10 + 8, 2, 100) end
    if spell == spells.resurrection or spell == spells.animateDead then return 10 * power end
    if spell == spells.prayer then return math.clamp(power // 40, 2, 100) end
    if spell == spells.haste then return math.clamp(power // 30, 2, 100) end
    if spell == spells.slow then return math.clamp(100 - power // 4, 20, 90) end
    if spell == spells.hypnotize then return 20 * power end
    return 0
end

return table.freeze({
    secret = secret,
    names = names, abilities = abilities, details = details, passives = passives, factionSpell = factionSpell,
    schools = schools, canStudy = canStudy, traits = traits, shoots = shoots,
    passive = passive, dodge = dodge, firstClass = firstClass, inherits = inherits,
    wasUndead = wasUndead, undeadTroops = undeadTroops, creditCap = creditCap, promotionFrom = promotionFrom,
    numbers = numbers, protection = protection, spellEffect = spellEffect,
})
