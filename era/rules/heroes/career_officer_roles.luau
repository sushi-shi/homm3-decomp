--!strict
local E = require("../api/events")
local C = require("../api/catalog")
local A = require("./career_basics")
local Skills = require("./career_skills")
local Records = require("./class_records")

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
    [0] = "Choose a class after defeating a stack.",
    [1] = "Extra melee strike at mastery.",
    [2] = "Shoots. Extra ranged strike at mastery.",
    [3] = "Cripples attackers at mastery.",
    [4] = "One more spell cast.",
    [5] = "Strengthens the commander's passive.",
    [6] = "Its aura strengthens troops beside it.",
    [7] = "Dodges attacks based on speed.",
    [8] = "Can rise once after death.",
    [9] = "Attacks with Fireball.",
    [10] = "",
    [11] = "Strikes harder against seventh-tier troops.",
    [12] = "Shoots for a share of the target's health.",
    [13] = "Counterattacks grow with each credit.",
    [14] = "Choose an offensive spell.",
    [15] = "Deploys machines in battle.",
    [16] = "Leadership earns career points.",
    [17] = "Can collect resources with attacks.",
    [18] = "Shoots. Its shots spread a Death Cloud.",
    [19] = "Drains life from actual damage.",
    [20] = "",
    [21] = "Deals extra damage to undead.",
    [22] = "Shoots additional targets.",
    [23] = "Takes less damage while surrounded.",
    [24] = "Choose a support spell.",
    [25] = "Learns a second passive.",
    [26] = "Can frighten nearby enemies.",
    [27] = "Gains damage for distance moved.",
    [28] = "Raises undead with attacks.",
    [29] = "Inherits a former ability and improves a trait with each kill.",
}
-- The same with the numbers, for the window of a class: what it can do, what
-- each credit adds, and what comes with mastery.
local details: {[Records.Role]: string} = {
    [0] = abilities[0],
    [1] = "Fights in close combat.\nEach credit: +0.75% damage.\nMastery: 33% chance of another strike in close combat.",
    [2] = "Can shoot.\nEach credit: +0.5% attack.\nMastery: 33% chance of another shot.",
    [3] = "Each credit: +0.5% defense and +0.25% health.\nMastery: a blow has a 50% chance to lower the target's attack and speed for the battle.",
    [4] = "Casts one more spell.\nEach credit: +2% spell power, and +1% with each level.\nMastery: critical spells are 15% more likely, for the hero too.",
    [5] = "Each credit: +0.5% spell power and +1% of the passive ability.\nMastery: +20% of the passive ability and 10 magic strength for the hero.",
    [6] = "Aura of Command: troops beside the Commander have 4 attack, 4 defense and 2 speed more.\nEach credit: +1% of the aura.\nMastery: the aura reaches one hex further.",
    [7] = "Dodges attacks. The faster, the more often.\nEach credit: +0.5% speed.\nMastery: one more strike.",
    [8] = "Partly undead, with less health. Morale, mind spells, Bless and Curse do nothing, and Animate Dead raises it.\nEach credit: +1% health.\nMastery: rises once in a battle with a quarter of its health.",
    [9] = "Strikes with a Fireball that spares friends and ignores resistance. Cannot shoot. An attack has a 33% chance to earn a credit.\nEach credit: +2% spell power and +0.5% health.\nMastery: strikes with an Inferno.",
    [10] = "",
    [11] = "Under the spell Slayer. 25% chance of another strike.\nEach credit: +2% damage against troops of the seventh tier.\nMastery: takes half the damage from them.",
    [12] = "Can shoot, once in each round. A hit adds 7% of the target's whole health, and 1% more for every 7 credits.\nMastery: shoots at close range too.",
    [13] = "Each credit: +0.25% defense, +0.2% health and +1% damage of a retaliation.\nMastery: 50% chance to retaliate twice.",
    [14] = "Casts one more spell and can buy spells of attack. More credits open more of them.\nEach credit and each level: +1% spell power.\nMastery: critical spells are 10% more likely, for the hero too.",
    [15] = "Deploys a war machine on its turn, and another one for every 40 credits.\nEach credit: +0.5% of the passive ability and of spell power.\nMastery: better machines.",
    [16] = "Brings the hero a class point of each kind for every 25 credits.\nMastery: acts twice in a round and knows no morale.",
    [17] = "Strikes once more, and a hit can bring a resource.\nEach credit: +1% of the resources.\nMastery: another strike and more resources.",
    [18] = "Partly undead, with less health. Can shoot, and its shots spread a Death Cloud.\nEach credit: +0.25% health and +1% damage of the cloud.\nMastery: a Power Lich with 20% more of everything.",
    [19] = "Partly undead, with less health. Heals by 25% of the damage that it deals in close combat.\nEach credit: +0.5% attack and +0.25% health.\nMastery: a Vampire Lord with 20% more of everything.",
    [20] = "",
    [21] = "25% chance of another strike.\nEach credit: +2% damage against the undead and all that does not live.\nMastery: under Bless and Prayer.",
    [22] = "Can shoot, and shoots at one more target for every 50 credits.\nMastery: at yet another one.",
    [23] = "Takes the damage of friends beside it, 1% less for every 4 credits.\nEach credit: +0.25% defense and +0.2% health.\nMastery: survives this once in a battle.",
    [24] = "Casts one more spell and can buy spells of support. More credits open more of them.\nEach credit and each level: +1% spell power.\nMastery: 15 magic strength for the hero.",
    [25] = "Has the passive ability of a second Commander, each at half its strength.\nEach credit: +1% of the passive ability and +0.5% spell power.",
    [26] = "Aura of fear: with an order of its own it can make enemies beside it lose their turn. Every 10 credits make it 1% more likely.\nMastery: when it kills an enemy's Commander, the army has 4 attack, 4 defense and 1 speed more.",
    [27] = "Each hex that it moves adds 1% to its damage for the battle, and more for every 50 credits.\nMastery: one more strike.",
    [28] = "Partly undead, with less health. Its attacks raise undead who fight at its side.\nEach credit: +0.25% health and more of the undead.\nMastery: an Elder Necromant with 20% more of everything, who raises better ones.",
    [29] = "Has no limit of credits and keeps the mastery of its former class.\nEach credit: +2% of a trait that is drawn.\nAbove 100 credits: +4%.",
}
local passives: {[Records.Passive]: string} = {
    [0] = "Paladin - experience",
    [1] = "Hierophant - tent healing",
    [2] = "Temple Guardian - mana",
    [3] = "Succubus - charm",
    [4] = "Soul Eater - skeletons",
    [5] = "Brute - gold",
    [6] = "Ogre Leader - ballista",
    [7] = "Shaman - attack and defense",
    [8] = "Astral Spirit - weaken enemies",
}

local factionSpell: {[C.Faction]: C.Spell} = {[0] = 37, 27, 17, 21, 39, 15, 43, 53, 69}
local schools: {[Records.Role]: {C.Spell}} = {
    [14] = {11, 13, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26},
    [24] = {27, 28, 29, 35, 38, 39, 48, 53, 54, 59, 60, 62, 65, 66},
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
    if path == 1 then return {[0] = 100, 70, 120 + quarter * 3, 90, 100, 60, 60, 50, -1, 0, 5} end
    if path == 11 then return {[0] = 100, 70, 150, 90, 90, 70, 70, 60, -1, 10, 15} end
    if path == 21 then return {[0] = 100, 80, 140, 100, 85, 80, 50, 70, -1, 15, 10} end

    if path == 2 then return {[0] = 120 + half, 75, 100, 90, 100, 75, 75, 50, -1, 0, 5} end
    if path == 12 then return {[0] = 145, 70, 110, 80, 90, 60, 75, 50, 1, 5, 10} end
    if path == 22 then return {[0] = 135, 80, 65, 80, 90, 60, 75, 50, 0, 5, 10} end

    if path == 3 then return {[0] = 85, 120 + half, 80, 110 + quarter, 90, 75, 90, 50, 1, 10, 20} end
    if path == 13 then return {[0] = 90, 130 + quarter, 80, 110 + fifth, 90, 90, 90, 60, 1, 10, 20} end
    if path == 23 then return {[0] = 80, 140 + quarter, 80, 120 + fifth, 90, 90, 90, 60, 1, 10, 20} end

    if path == 4 then return {[0] = 75, 85, 75, 90, 80, 119 + 2 * credits + level, 110, 50, 0, 20, 20} end
    if path == 14 then return {[0] = 80, 90, 80, 90, 80, 139 + credits + level, 110, 60, 1, 20, 20} end
    if path == 24 then return {[0] = 80, 90, 80, 100, 100, 139 + credits + level, 110, 60, 1, 20, 20} end

    if path == 5 then
        local passive = 120 + credits + (if master then 20 else 0)
        return {[0] = 75, 110, 75, 100, 110, 100 + half, passive, 60, 1, 10, 10}
    end
    if path == 15 then return {[0] = 80, 115, 80, 100, 100, 100 + half, 140 + half, 70, 1, 15, 15} end
    if path == 25 then return {[0] = 80, 100, 80, 110, 100, 100 + half, 120 + credits, 70, 0, 15, 15} end

    if path == 6 then return {[0] = 90, 90, 90, 110, 90, 100, 110, 120 + credits, 1, 10, 10} end
    if path == 16 then return {[0] = 80, 90, 80, 110, 90, 80, 80, 140, 0, 15, 15} end
    if path == 26 then return {[0] = 90, 100, 80, 110, 90, 100, 100, 140, 1, 15, 15} end

    if path == 7 then return {[0] = 75, 80, 75, 90, 110 + half, 85, 100, 50, 2, 10, 10} end
    if path == 17 then return {[0] = 60, 100, 60, 100, 130, 90, 85, 60, 1, 15, 15} end
    if path == 27 then return {[0] = 80, 90, 80, 90, 130, 80, 85, 60, 1, 15, 15} end

    if path == 8 then return {[0] = 90, 85, 100, 66 + credits, 90, 90, 80, 50, 1, 5, 0} end
    if path == 18 then return {[0] = 90, 90, 100, 80 + quarter, 100, 90, 100, 60, 1, 20, 5} end
    if path == 28 then return {[0] = 90, 90, 90, 85 + quarter, 90, 90, 100, 60, 1, 20, 5} end
    if path == 19 then return {[0] = 90 + half, 90, 90, 75 + quarter, 90, 90, 80, 60, 1, 20, 5} end

    if path == 9 then return {[0] = 1, 80, 1, 90 + half, 100, 110 + 2 * credits, 120, 100, 1, 10, 25} end
    if path == 29 then return {[0] = 100, 100, 100, 100, 100, 100, 100, 100, 0, 10, 10} end
    return {[0] = 100, 100, 100, 100, 100, 100, 100, 100, 0, 0, 5}
end

local function shoots(path: Records.Role): boolean
    return A.oneOf(path, {2, 12, 22, 18})
end

local function passive(o: Records.Officer, faction: Records.Passive): boolean
    -- An Arcanist's second passive can help a tent even when the officer
    -- is absent from the battlefield.
    return (not o.reserve and o.faction == faction) or bit32.btest(o.second, bit32.lshift(1, faction))
end

local function dodge(speed: number): number
    if speed >= 100 then return 75 end
    if speed > 80 then return 60 end
    if speed > 65 then return 55 end
    return math.min(50, speed)
end

local function creditCap(h: {read commander: Records.Role, read hero: C.Hero}, npc: E.Commander): number
    if h.commander == 29 then return 9999 end
    local cap = (if h.hero == C.hero.pasis then 4 else 3) * (npc.level + 1) + 17
    for i = 0, #npc.equipment - 1 do
        if npc.equipment[i] == C.item.helmOfImmortality then cap += 30 end
    end
    return math.min(cap, 9999)
end

local function promotionFrom(path: Records.Role, target: Records.Role, unlock: number): boolean
    if target == 29 then return bit32.btest(unlock, 2) end
    if path < 1 or path > 8 then return false end
    return target == path + 10 or target == path + 20 or (path == 8 and target == 19)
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
    return math.clamp(o.golem + magic[o.magic] + Skills.rankValue(C.skill.magicResistance, resistance), 0, 100)
end

local function spellEffect(spell: C.Spell, power: number): number
    if spell == 27 or spell == 28 then return math.clamp(100 - power // 5, 20, 80) end
    if spell == 29 then return math.clamp(power // 10 + 8, 2, 100) end
    if spell == 38 or spell == 39 then return 10 * power end
    if spell == 48 then return math.clamp(power // 40, 2, 100) end
    if spell == 53 then return math.clamp(power // 30, 2, 100) end
    if spell == 54 then return math.clamp(100 - power // 4, 20, 90) end
    if spell == 60 then return 20 * power end
    return 0
end

return table.freeze({
    secret = secret,
    names = names, abilities = abilities, details = details, passives = passives, factionSpell = factionSpell,
    schools = schools, canStudy = canStudy, traits = traits, shoots = shoots,
    passive = passive, dodge = dodge, creditCap = creditCap, promotionFrom = promotionFrom,
    numbers = numbers, protection = protection, spellEffect = spellEffect,
})
