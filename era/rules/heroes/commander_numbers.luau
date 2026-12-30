--!strict
local C = require("../api/catalog")
local G = require("../api/game")
local T = require("../api/text")
local Traits = require("./commanders")

local stat = Traits.stat
local resistance = stat.resistance
local class = Traits.class
local talent = Traits.talent

-- Each row gives the bonus at ranks one through five. Health and damage
-- are percentages and each new piece of gear applies to the trained value.
local ordinary = {
    {2, 5, 9, 15, 25}, {4, 10, 18, 30, 50}, {10, 25, 45, 70, 100}, {10, 25, 45, 70, 100},
    {1, 3, 6, 14, 29}, {1, 2, 3, 4, 6}, {5, 15, 35, 60, 90},
}
local enhanced = {
    {4, 10, 18, 30, 50}, {8, 20, 36, 60, 100}, {20, 50, 90, 140, 200}, {20, 50, 90, 140, 200},
    {2, 5, 10, 20, 40}, {2, 3, 5, 7, 9}, {10, 20, 40, 65, 90},
}
local careerArmor = {3, 7, 12, 18, 25}
local careerResistance = {5, 10, 15, 25, 35}

local function grow(values: {number}, index: Traits.Stat, bonus: number)
    local slot = index + 1
    if index == stat.health or index == stat.damage then
        values[slot] += values[slot] * bonus // 100
    else
        values[slot] += bonus
    end
end

-- What the numbers depend on: the record and the skills of the hero.
type Facts = {read npc: Traits.Commander, read enhanced: boolean, read heroAttack: number, read heroDefense: number}

-- How far an artifact has come. The sheet chooses the words for it.
export type Gear = {
    bonus: number, nextBonus: number, winsToNext: number,
    bow: "ordinary" | "archer" | "archerTrained" | "trainee" | "ranged" | "walls" | "trained",
    winsToShoot: number, winsToClearWalls: number, winsToLongShot: number,
}
export type Numbers = {
    attack: number, defense: number, hp: number, low: number, high: number, speed: number,
    resistance: number,      -- in percent
    power: number,           -- of its spell, `displayPower` on the sheet
    displayPower: number,
    spell: C.Spell,
    taught: boolean,         -- the player chose it, the texts of its class are about another one
    additional: C.Spell, casts: number, spellRank: C.Mastery, shots: number,
    ranged: boolean, flight: boolean, twice: boolean, freeAttack: boolean, adjacent: boolean, breath: boolean,
    charge: boolean, fear: boolean, regeneration: boolean, overWalls: boolean, longShot: boolean, closeShot: boolean,
    block: C.Amount, penetration: number, paralyze: number, absorb: number,  -- in percent
    deathStare: boolean, poison: boolean,
    ward: "none" | "fireShield" | "mirror",
    counters: number,
    aim: boolean,            -- the hero's player aims the Ballista
    share: number,           -- percent of the hero's skills that count again
    bribe: number, lure: number,
    next: number,            -- the experience for the next level
    title: string,
    classText: string,       -- replaces the text about the first power of the class
    worth: number,
    gear: {[Traits.Place]: Gear},
}

local function blank(): Numbers
    local gear: {[Traits.Place]: Gear} = {}
    for i = Traits.place.first, Traits.place.last do
        gear[i] = {bonus = 0, nextBonus = 0, winsToNext = 0, bow = "ordinary",
            winsToShoot = 0, winsToClearWalls = 0, winsToLongShot = 0}
    end
    return {
        attack = 0, defense = 0, hp = 1, low = 0, high = 0, speed = 1, resistance = 0, power = 0, displayPower = 0,
        spell = C.spell.none, taught = false, additional = C.spell.none, casts = 0, spellRank = C.mastery.none,
        shots = 0,
        ranged = false, flight = false, twice = false, freeAttack = false, adjacent = false, breath = false,
        charge = false, fear = false, regeneration = false, overWalls = false, longShot = false, closeShot = false,
        block = 0, penetration = 0, paralyze = 0, absorb = 0, deathStare = false, poison = false,
        ward = "none", counters = 0, aim = false, share = 0, bribe = 0, lure = 0, next = 0,
        title = "", classText = "", worth = 0, gear = gear,
    }
end

local function trainedValues(e: Facts, ring: boolean, classes: boolean): {number}
    local c = e.npc
    local hp = G.measure("health", 40, { of = "wog_commanders", level = c.level + 1, low = 1, high = 1000000 })
    local damage = G.measure("power", 12, { of = "wog_commanders", level = c.level + 1, low = 1, high = 1000000 })
    local values = {
        5 + c.stones[Traits.stone.attack], 5 + c.stones[Traits.stone.defense], hp, damage,
        1 + c.stones[Traits.stone.magic], (if e.enhanced then 5 else 4) + c.stones[Traits.stone.speed], 5,
    }
    for i = stat.attack, resistance do
        local rank: C.Mastery = if i == resistance then c.resistanceRank else c.skills[i]
        if ring then rank = math.max(C.mastery.advanced, rank) end
        if rank == C.mastery.none then continue end
        local curve = if e.enhanced then enhanced[i + 1] else ordinary[i + 1]
        if classes and not e.enhanced then
            if i == stat.attack or i == stat.defense then curve = careerArmor end
            if i == resistance then curve = careerResistance end
        end
        grow(values, i, curve[rank])
    end
    return values
end

local function bow(r: Numbers, gear: Gear, wins: number, archer: boolean)
    gear.winsToShoot = if archer then 0 else math.max(0, 5 - wins)
    gear.winsToClearWalls = if archer then 0 else math.max(0, 25 - wins)
    gear.winsToLongShot = math.max(0, (if archer then 25 else 50) - wins)
    r.ranged = gear.winsToShoot == 0
    r.overWalls = gear.winsToClearWalls == 0
    r.longShot = gear.winsToLongShot == 0
    if archer then
        gear.bow = if r.longShot then "archerTrained" else "archer"
    elseif r.longShot then
        gear.bow = "trained"
    elseif r.overWalls then
        gear.bow = "walls"
    else
        gear.bow = if r.ranged then "ranged" else "trainee"
    end
end

local item = C.item
local growth = {
    [item.axeOfSmashing] = { stat = stat.attack, base = 5, interval = 6 },
    [item.mithrilMail] = { stat = stat.health, base = 12, interval = 1 },
    [item.swordOfSharpness] = { stat = stat.damage, base = 12, interval = 1 },
    [item.pendantOfSorcery] = { stat = stat.magic, base = 1, interval = 10 },
    [item.bootsOfHaste] = { stat = stat.speed, base = 1, interval = 10 },
    [item.hardenedShield] = { stat = stat.defense, base = 5, interval = 6 },
}

local function equipment(c: Traits.Commander, r: Numbers, values: {number})
    local archer = Traits.has(c.abilities, talent.shooting)
    r.ranged = archer
    for i = Traits.place.first, #c.equipment - 1 do
        local id = c.equipment[i]
        local won = c.battles[i]
        if id == item.bowOfSeeking then bow(r, r.gear[i], won, archer) end
        local bonus = growth[id]
        if not bonus then continue end
        local progress = r.gear[i]
        progress.bonus = bonus.base + won // bonus.interval
        progress.nextBonus = progress.bonus + 1
        progress.winsToNext = bonus.interval - won % bonus.interval
        grow(values, bonus.stat, progress.bonus)
    end
end

local summonWeights = {1, 1, 4, 27, 256, 3125}
local function summonPower(rank: C.Mastery, power: number): number
    local weight = summonWeights[rank + 1]
    local amount = math.round((power * weight + 1) / (weight + 1))
    local value = 0
    while amount > 0.70 do
        amount /= 2
        value += 1
    end
    return value
end

local function describe(e: Facts, r: Numbers)
    local c = e.npc
    r.title = Traits.roles[c.faction + 1].name
    if G.enabled("field_artillery") then
        if c.faction == class.hierophant then r.classText = T.field_artillery.openGroundTent() end
        if c.faction == class.ogre then r.classText = T.field_artillery.openGroundBallista() end
    end
end

-- What the talents add. The captain of a bank has them without a hero. In
-- Advanced Classes the class system resolves blocking, healing and
-- resistance of an officer itself.
local function talents(bits: number, owned: boolean, enhanced: boolean, r: Numbers)
    local classes = G.enabled("advanced_classes")
    local officer = owned and classes
    local function has(id: Traits.Talent): boolean
        return Traits.has(bits, id)
    end
    r.shots, r.spellRank = 24, C.mastery.advanced
    r.penetration = if has(talent.pierce) then (if classes then 25 else 50) else 0
    r.fear = has(talent.fear)
    r.freeAttack = has(talent.freeAttack)
    r.counters = if has(talent.unlimited) then 1000 else 0
    r.adjacent = has(talent.adjacent)
    if has(talent.shield) then r.ward = if enhanced then "mirror" else "fireShield" end
    r.block = if not officer and has(talent.block) then 30 else 0
    r.twice = has(talent.twice)
    r.paralyze = if has(talent.paralyze) then 50 else 0
    r.regeneration = not officer and has(talent.regenerate)
    r.absorb = if officer then 0 else r.resistance
    r.deathStare = has(talent.stare)
    r.poison = enhanced and r.deathStare
    r.charge = has(talent.charge)
    r.flight = has(talent.flight)
end

-- The computer compares armies with this estimate.
local function worth(e: Facts, r: Numbers): number
    if e.npc.status ~= "alive" then return 0 end
    local offense = r.speed * (if r.ranged then 2 else 1) * r.high * (r.attack + e.heroAttack)
    return math.clamp((offense + r.hp * (r.defense + e.heroDefense)) // 4, 0, 2147483647)
end

local function numbers(e: Facts, r: Numbers)
    local c = e.npc
    local role = Traits.roles[c.faction + 1]
    local classes = G.enabled("advanced_classes")
    local ring = Traits.wearing(c, item.slavasRingOfPower)
    local values = trainedValues(e, ring, classes)
    equipment(c, r, values)

    local function has(id: Traits.Talent): boolean
        return Traits.has(c.abilities, id)
    end
    r.attack = math.clamp(values[stat.attack + 1], 0, 1000)
    r.defense = math.clamp(values[stat.defense + 1], 0, 1000)
    r.hp = math.clamp(values[stat.health + 1], 0, 1000000)
    r.high = math.clamp(values[stat.damage + 1], 0, 1000000)
    r.low = if has(talent.maximum) then r.high else r.high // 2
    r.speed = math.clamp(values[stat.speed + 1], 0, 99)
    r.resistance = math.clamp(values[resistance + 1], 0, 100)
    r.displayPower = math.clamp(values[stat.magic + 1], 0, 1000000)
    r.power = r.displayPower
    if e.enhanced and c.faction == class.spirit then r.power = summonPower(c.skills[stat.magic], r.power) end
    if c.faction == class.soulEater then r.power = math.max(1, r.power // 4) end
    r.spell = if e.enhanced and c.faction == class.guardian then C.spell.prayer else role.spell
    r.additional = if e.enhanced then role.second else C.spell.none
    r.casts = math.max(if ring then 2 else 1, c.skills[stat.magic] + 1)
    local percent = math.min(20, 5 + c.level // 2)
    r.share = if c.faction == class.shaman and not classes then 50 else 0
    r.bribe = if c.faction == class.succubus and not classes then percent else 0
    r.lure = if c.faction == class.spirit and not classes then percent else 0
    talents(c.abilities, true, e.enhanced, r)
    r.aim = c.faction == class.ogre
    r.breath = Traits.wearing(c, item.dragonEyeRing)
    r.worth = worth(e, r)
    r.next = Traits.nextLevel(c.level)
    describe(e, r)
end

-- The numbers of a Commander, with the skills that its hero has now.
local function measure(c: Traits.Commander, attack: number, defense: number): Numbers
    local r = blank()
    numbers({npc = c, enhanced = Traits.enhanced(), heroAttack = attack, heroDefense = defense}, r)
    return r
end

return table.freeze({blank = blank, measure = measure, talents = talents})
