--!strict
-- The Commander of a hero: a companion with a class, levels, six basic skills,
-- fifteen talents and up to six artifacts of its own. Its numbers are saved
-- fields that stay with the hero for the next map of a campaign. The engine
-- knows nothing of them. A rule that needs a Commander requires this module:
--
--     local c = Commanders.of(hero)
--     if c and c.status == "alive" then ... end
local C = require("../api/catalog")
local G = require("../api/game")
local State = require("../api/state")
local W = require("../api/world")
local Careers = require("./careers")
local Signature = require("./signature_spells")
local game = W.game

local class = table.freeze({
    paladin = 0, hierophant = 1, guardian = 2, succubus = 3, soulEater = 4,
    brute = 5, ogre = 6, shaman = 7, spirit = 8,
})
local stat = table.freeze({
    attack = 0, defense = 1, health = 2, damage = 3, magic = 4, speed = 5,
})
local stats = table.freeze({"Attack", "Defense", "Health", "Damage", "Magic", "Speed"})

-- The fifteen talents follow the pairs of basic skills: attack with defense,
-- attack with health and so on. They are bits of `abilities`.
local talent = table.freeze({
    pierce = 0, fear = 1, maximum = 2, freeAttack = 3, shooting = 4,
    unlimited = 5, adjacent = 6, shield = 7, block = 8, twice = 9,
    paralyze = 10, regenerate = 11, stare = 12, charge = 13, flight = 14,
})
local talents = {
    "Pierce defense", "Fear", "Maximum damage", "No retaliation", "Shooting",
    "Endless retaliation", "Attack all adjacent", "Fire Shield", "Block", "Double strike",
    "Paralysis", "Regeneration", "Death stare", "Charge", "Flight",
}

-- "spell" is what the class casts, "second" what an enhanced one adds.
local roles = table.freeze({
    { name = "Paladin", spell = 37, second = 41, innate = talent.unlimited },
    { name = "Hierophant", spell = 27, second = 49, innate = talent.shield },
    { name = "Temple Guardian", spell = 44, second = -1, innate = talent.shooting },
    { name = "Succubus", spell = 29, second = 43, innate = talent.flight },
    { name = "Soul Eater", spell = 39, second = -1, innate = talent.fear },
    { name = "Brute", spell = 43, second = 46, innate = talent.freeAttack },
    { name = "Ogre Leader", spell = 46, second = 58, innate = talent.block },
    { name = "Shaman", spell = 53, second = 51, innate = talent.stare },
    { name = "Astral Spirit", spell = 58, second = -1, innate = talent.pierce },
})

-- The experience for each level. The saved level begins at zero, the sheet
-- shows levels 1 to 75.
local levels = {
    0, 1000, 2000, 3200, 4600, 6200, 8000, 10000, 12200, 14700,
    17500, 20600, 24320, 28784, 34140, 40567, 48279, 57533, 68637, 81961,
    97949, 117134, 140156, 167782, 200933, 240714, 288451, 345735, 414475, 496963,
    595948, 714730, 857268, 1028313, 1233567, 1479871, 1775435, 2130111, 2555722, 3066455,
    3679334, 4414788, 5297332, 6356384, 7627246, 9152280, 10982320, 13178368, 15813625, 18975933,
    22770702, 27324424, 32788890, 39346249, 47215079, 56657675, 67988790, 81586128, 97902933, 117483099,
    140979298, 169174736, 203009261, 243610691, 292332407, 350798469, 420957739, 505148863, 606178211, 727413428,
    872895688, 1047474816, 1256969772, 1508363724, 1810036464,
}
local maxLevel, maxRank = #levels - 1, 5

export type Status = "absent" | "alive" | "dead"
export type Commander = {
    status: Status,
    faction: number,
    level: number,           -- from 0
    experience: number,
    skills: {number},        -- 0 to 5, rank 0 to 5 of each `stat`
    abilities: number,       -- one bit for each `talent`
    lessons: number,         -- one bit for each Witch Hut subject it studied
    equipment: {number},     -- 0 to 5, an artifact or -1
    battles: {number},       -- the battles won with each of them
    stones: {number},        -- 0 to 3, gains in magic, attack, defense and speed
    spoils: boolean,         -- the next experience after a battle pays a Brute
    resistanceRank: number,
}

type Field = State.Saved<W.Hero>
local function row(name: string, count: number): {Field}
    local fields: {Field} = {}
    for i = 0, count - 1 do fields[i] = State.career(name .. "." .. tostring(i)) end
    return table.freeze(fields)
end

-- 0 nobody asked yet, 1 none, 2 alive, 3 dead.
local kept = State.career("commander.status")
local states: {Status} = {"absent", "alive", "dead"}
local single = {
    faction = State.career("commander.faction"), level = State.career("commander.level"),
    experience = State.career("commander.experience"), abilities = State.career("commander.abilities"),
    lessons = State.career("commander.lessons"), resistanceRank = State.career("commander.resistance"),
}
local spoils = State.career("commander.spoils")
local skills, equipment = row("commander.skill", 6), row("commander.gear", 6)
local battles, stones = row("commander.battles", 6), row("commander.stone", 4)

local function enabled(): boolean
    return G.provider("commanders") == "wog_commanders"
end

local function enhanced(): boolean
    return enabled() and G.enabled("enhanced_commanders")
end

local function chosen(): boolean
    return G.enabled("commander_class")
end

local function starts(): boolean
    return not G.enabled("hire_commanders") and not chosen()
end

-- How many of the six basic skills a Commander can learn.
local function limit(): number
    return if G.enabled("six_commander_skills")
        then G.measure("limit", 4, { of = "six_commander_skills", low = 4, high = 6 })
        else 4
end

local function has(bits: number, id: number): boolean
    return bit32.btest(bits, bit32.lshift(1, id))
end

local function innate(faction: number): number
    return bit32.lshift(1, roles[faction + 1].innate)
end

-- What the specialty of a hero teaches every Commander of that hero.
local function gifts(hero: W.Hero): number
    if not G.enabled("specialization") then return 0 end
    local bonus = Signature.benefit(hero.specialty, hero.specialtySubject, math.max(1, hero.level))
    return if bonus and bonus.kind == "commander" then bonus.mask else 0
end

local function none(faction: number): Commander
    return {
        status = "absent", faction = faction, level = 0, experience = 0, abilities = 0, lessons = 0,
        skills = {[0] = 0, 0, 0, 0, 0, 0}, equipment = {[0] = -1, -1, -1, -1, -1, -1},
        battles = {[0] = 0, 0, 0, 0, 0, 0}, stones = {[0] = 0, 0, 0, 0},
        spoils = false, resistanceRank = 0,
    }
end

-- A hero nobody looked at yet has the Commander that every hero starts with.
local function fresh(hero: W.Hero): Commander
    local c = none(hero.profession // 2)
    if starts() then
        c.status = "alive"
        if enhanced() then c.abilities = innate(c.faction) end
    end
    return c
end

local function read(hero: W.Hero): Commander
    local state = kept:get(hero)
    if state == 0 then return fresh(hero) end
    local c = none(single.faction:get(hero))
    c.status = states[state]
    c.level, c.experience = single.level:get(hero), single.experience:get(hero)
    c.abilities, c.lessons = single.abilities:get(hero), single.lessons:get(hero)
    c.resistanceRank, c.spoils = single.resistanceRank:get(hero), spoils:on(hero)
    for i = 0, 5 do
        c.skills[i] = skills[i]:get(hero)
        c.equipment[i] = equipment[i]:get(hero) - 1
        c.battles[i] = battles[i]:get(hero)
    end
    for i = 0, 3 do c.stones[i] = stones[i]:get(hero) end
    return c
end

-- Without a Commander the officer's class goes as well. The free spell of a
-- class is that of its faction, so another faction forgets the choice.
local function save(hero: W.Hero, c: Commander)
    if c.status == "absent" then
        Careers.dismissOfficer(hero)
    elseif kept:get(hero) ~= 0 and single.faction:get(hero) ~= c.faction then
        Careers.changeFaction(hero)
    end
    kept:set(hero, assert(table.find(states, c.status)))
    single.faction:set(hero, c.faction)
    single.level:set(hero, c.level)
    single.experience:set(hero, c.experience)
    single.abilities:set(hero, c.abilities)
    single.lessons:set(hero, c.lessons)
    single.resistanceRank:set(hero, c.resistanceRank)
    spoils:mark(hero, c.spoils)
    for i = 0, 5 do
        skills[i]:set(hero, c.skills[i])
        equipment[i]:set(hero, c.equipment[i] + 1)
        battles[i]:set(hero, c.battles[i])
    end
    for i = 0, 3 do stones[i]:set(hero, c.stones[i]) end
end

-- The Commander of a hero, dead or alive. Nothing without one.
local function of(hero: W.Hero?): Commander?
    if not hero or not enabled() then return nil end
    local c = read(hero)
    return if c.status == "absent" then nil else c
end

local function alive(hero: W.Hero?): Commander?
    local c = of(hero)
    return if c and c.status == "alive" then c else nil
end

local function trained(ranks: {number}, threshold: number): number
    local count = 0
    for i = 0, 5 do
        if ranks[i] >= threshold then count += 1 end
    end
    return count
end

-- Whether it could learn a basic skill or improve it.
local function canStudy(c: Commander, id: number): boolean
    local rank = c.skills[id]
    return rank < maxRank and (rank > 0 or trained(c.skills, 1) < limit())
end

-- The two basic skills that a talent belongs to.
local function parents(id: number): (number, number)
    local a = 0
    while id >= 5 - a do
        id -= 5 - a
        a += 1
    end
    return a, a + 1 + id
end

local function wearing(c: {read equipment: {number}}, item: number): boolean
    for i = 0, 5 do
        if c.equipment[i] == item then return true end
    end
    return false
end

-- Its own artifacts, the ten from the Axe of Smashing to Slava's Ring.
local function wearable(item: number): boolean
    return item >= C.item.axeOfSmashing and item <= C.item.slavasRingOfPower
end

local function talentName(id: number, better: boolean): string
    if better and id == talent.shield then return "Magic Mirror" end
    if better and id == talent.stare then return "Poison" end
    return talents[id + 1]
end

local function nextLevel(level: number): number
    return levels[level + 2] or 0
end

-- The stack of a hero's own Commander. The guards of a site and a summons
-- have the same creatures but no record.
-- A side of the field has nine such creatures, the attacker's come first.
local function figure(creature: number): boolean
    return creature >= C.creature.paladinA and creature < C.creature.paladinA + 18
end

local function leads(stack: W.Stack): boolean
    return stack.slot == 0 and stack.owner ~= nil and enabled() and figure(stack.creature) and stack:is(C.trait.unique)
end

local function stack(battle: W.Battle, side: number): W.Stack?
    for _, one in ipairs(battle:stacks(side)) do
        if leads(one) then return one end
    end
    return nil
end

-- Its name in the tables of WoG, one for each hero.
local function name(hero: W.Hero): string
    local text = game:cell("znpc01.txt", hero.id, 0)
    return if text then string.sub(text, 1, 31) else ""
end

return table.freeze({
    class = class, stat = stat, stats = stats, talent = talent, roles = roles,
    maxLevel = maxLevel, maxRank = maxRank, nextLevel = nextLevel,
    enabled = enabled, enhanced = enhanced, chosen = chosen, starts = starts, limit = limit,
    of = of, alive = alive, read = read, save = save, none = none, fresh = fresh, kept = kept,
    has = has, innate = innate, gifts = gifts, trained = trained, canStudy = canStudy, wearing = wearing,
    wearable = wearable, leads = leads, stack = stack, figure = figure, parents = parents, talentName = talentName, name = name,
})
