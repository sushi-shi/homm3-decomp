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

-- The classes. Each faction has one, with the number of the faction.
export type Class = number
local class = table.freeze({
    paladin = 0, hierophant = 1, guardian = 2, succubus = 3, soulEater = 4,
    brute = 5, ogre = 6, shaman = 7, spirit = 8,
})
-- The six basic skills. Resistance has a rank of its own beside them.
export type Stat = number
local stat = table.freeze({
    attack = 0, defense = 1, health = 2, damage = 3, magic = 4, speed = 5, resistance = 6,
})
local stats = table.freeze({"Attack", "Defense", "Health", "Damage", "Magic", "Speed"})

-- The fifteen talents follow the pairs of basic skills: attack with defense,
-- attack with health and so on. They are bits of `abilities`.
export type Talent = number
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

-- What a new level can teach: a basic skill, or from 6 on a talent.
export type Promotion = number
local promotion = table.freeze({none = -1, skill = 0, talent = 6})

-- The six places for its artifacts have no names of their own. The search for
-- a free one ends with `full`.
export type Place = number
local place = table.freeze({none = -1, first = 0, last = 5, full = 6})

-- The Power Stones by what they strengthen.
export type Stone = number
local stone = table.freeze({magic = 0, attack = 1, defense = 2, speed = 3})

-- The rows of znpc00.txt. In znpc00a.txt enhanced Commanders have words of
-- their own in the same rows. Where several rows belong together this is the
-- first one, and what chooses the row counts from 0.
export type Line = number
local line = table.freeze({
    spellName = 1, classHint = 10, classText = 19,         -- one for each class
    talentHint = 28, talentText = 64,                      -- by the two basic skills of a talent, 6 * a + b
    skillHint = 100, skillText = 136,                      -- by skill and rank, 6 * skill + rank
    charmed = 172, foesLeft = 173, troopsLeft = 174, bodiesSold = 175,
    noGoldToHire = 176, hire = 177, noGoldToRevive = 178, revive = 179,
    about = 180, noCommander = 181, notForHire = 182,
    needsGuild = 182,                                      -- and the level of the guild, from 1
    biography = 186,                                       -- one for each class
    levelReached = 195, levelAndPower = 196, resistanceAndTalents = 197, casts = 198, talentLetters = 199,
    amountOf = 200,
    portrait = 201,                                        -- one for each class
    unknownArtifact = 210, uselessNow = 211, placesFull = 212, noPassing = 213, backpackFull = 214,
    biographyHint = 215,
    className = 216,                                       -- one for each class
    artifactHint = 225,
    artifactText = 226,                                    -- one for each of its artifacts
    ringSkillText = 236,                                   -- one for each basic skill
    classNameHint = 242, sameArtifact = 243,
    bowArcher = 244, bowArcherTrained = 245, bowTrainee = 246, bowRanged = 247, bowWalls = 248, bowTrained = 249,
    blocked = 250,
    opal = 251, ruby = 252, sapphire = 253, emerald = 254, -- the four Power Stones
    yours = 255, permanentBonus = 256, returned = 257,
})
-- The columns of znpc00.txt after the notes of its authors. A few rows have a
-- second text: the spell of a class, and a talent that is still to come.
export type Column = number
local column = table.freeze({note = 0, text = 1, other = 2})
-- The columns of znpc01.txt, which has a row for each hero.
export type PersonalColumn = number
local personalColumn = table.freeze({name = 0, biography = 1})

-- "spell" is what the class casts, "second" what an enhanced one adds.
local roles = table.freeze({
    { name = "Paladin", spell = C.spell.cure, second = C.spell.bless, innate = talent.unlimited },
    { name = "Hierophant", spell = C.spell.shield, second = C.spell.mirth, innate = talent.shield },
    { name = "Temple Guardian", spell = C.spell.precision, second = C.spell.none, innate = talent.shooting },
    { name = "Succubus", spell = C.spell.fireShield, second = C.spell.bloodLust, innate = talent.flight },
    { name = "Soul Eater", spell = C.spell.animateDead, second = C.spell.none, innate = talent.fear },
    { name = "Brute", spell = C.spell.bloodLust, second = C.spell.toughSkin, innate = talent.freeAttack },
    { name = "Ogre Leader", spell = C.spell.toughSkin, second = C.spell.counterstroke, innate = talent.block },
    { name = "Shaman", spell = C.spell.tailWind, second = C.spell.fortune, innate = talent.stare },
    { name = "Astral Spirit", spell = C.spell.counterstroke, second = C.spell.none, innate = talent.pierce },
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
local maxLevel, maxRank = #levels - 1, C.mastery.last

export type Status = "absent" | "alive" | "dead"
export type Commander = {
    status: Status,
    faction: Class,
    level: number,           -- from 0
    experience: number,
    skills: {[Stat]: C.Mastery},
    abilities: number,       -- one bit for each `talent`
    lessons: number,         -- one bit for each Witch Hut subject it studied
    equipment: {[Place]: C.Item},
    battles: {[Place]: number},     -- the battles won with each of them
    stones: {[Stone]: number},      -- what they have added
    spoils: boolean,         -- the next experience after a battle pays a Brute
    resistanceRank: C.Mastery,
}

type Field = State.Saved<W.Hero>
local function row(name: string, count: number): {Field}
    local fields: {Field} = {}
    for i = 0, count - 1 do fields[i] = State.career(name .. "." .. tostring(i)) end
    return table.freeze(fields)
end

-- How the status is saved. `none` is a hero whom nobody asked about yet.
export type Record = number
local record = table.freeze({none = 0, absent = 1, alive = 2, dead = 3})
local kept = State.career("commander.status") :: State.Saved<W.Hero, Record>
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
local function limit(): C.Amount
    return if G.enabled("six_commander_skills")
        then G.measure("limit", 4, { of = "six_commander_skills", low = 4, high = 6 })
        else 4
end

local function has(bits: number, id: number): boolean
    return bit32.btest(bits, bit32.lshift(1, id))
end

local function innate(faction: Class): number
    return bit32.lshift(1, roles[faction + 1].innate)
end

-- What the specialty of a hero teaches every Commander of that hero.
local function gifts(hero: W.Hero): number
    if not G.enabled("specialization") then return 0 end
    local bonus = Signature.benefit(hero.specialty, hero.specialtySubject, math.max(1, hero.level))
    return if bonus and bonus.kind == "commander" then bonus.mask else 0
end

local function none(faction: Class): Commander
    local unlearned, nothing = C.mastery.none, C.item.none
    return {
        status = "absent", faction = faction, level = 0, experience = 0, abilities = 0, lessons = 0,
        skills = {[stat.attack] = unlearned, unlearned, unlearned, unlearned, unlearned, unlearned},
        equipment = {[place.first] = nothing, nothing, nothing, nothing, nothing, nothing},
        battles = {[place.first] = 0, 0, 0, 0, 0, 0}, stones = {[stone.magic] = 0, 0, 0, 0},
        spoils = false, resistanceRank = unlearned,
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
    if state == record.none then return fresh(hero) end
    local c = none(single.faction:get(hero))
    c.status = states[state]
    c.level, c.experience = single.level:get(hero), single.experience:get(hero)
    c.abilities, c.lessons = single.abilities:get(hero), single.lessons:get(hero)
    c.resistanceRank, c.spoils = single.resistanceRank:get(hero), spoils:on(hero)
    for i: C.Amount = 0, 5 do
        c.skills[i] = skills[i]:get(hero)
        c.equipment[i] = equipment[i]:get(hero) - 1
        c.battles[i] = battles[i]:get(hero)
    end
    for i: Stone = stone.magic, stone.speed do c.stones[i] = stones[i]:get(hero) end
    return c
end

-- Without a Commander the officer's class goes as well. The free spell of a
-- class is that of its faction, so another faction forgets the choice.
local function save(hero: W.Hero, c: Commander)
    if c.status == "absent" then
        Careers.dismissOfficer(hero)
    elseif kept:get(hero) ~= record.none and single.faction:get(hero) ~= c.faction then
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
    for i: C.Amount = 0, 5 do
        skills[i]:set(hero, c.skills[i])
        equipment[i]:set(hero, c.equipment[i] + 1)
        battles[i]:set(hero, c.battles[i])
    end
    for i: Stone = stone.magic, stone.speed do stones[i]:set(hero, c.stones[i]) end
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

local function trained(ranks: {[Stat]: C.Mastery}, threshold: C.Mastery): C.Amount
    local count = 0
    for i: Stat = stat.attack, stat.speed do
        if ranks[i] >= threshold then count += 1 end
    end
    return count
end

-- Whether it could learn a basic skill or improve it.
local function canStudy(c: Commander, id: Stat): boolean
    local rank: C.Mastery = c.skills[id]
    return rank < maxRank and (rank > C.mastery.none or trained(c.skills, C.mastery.basic) < limit())
end

-- The two basic skills that a talent belongs to. Each skill `a` shares one with
-- every skill after it.
local function parents(id: Talent): (Stat, Stat)
    local a = stat.attack
    while id >= stat.speed - a do
        id -= stat.speed - a
        a += 1
    end
    return a, a + 1 + id
end

local function wearing(c: {read equipment: {[Place]: C.Item}}, item: C.Item): boolean
    for i: Place = place.first, place.last do
        if c.equipment[i] == item then return true end
    end
    return false
end

-- Its own artifacts, the ten from the Axe of Smashing to Slava's Ring.
local function wearable(item: C.Item): boolean
    return item >= C.item.axeOfSmashing and item <= C.item.slavasRingOfPower
end

local function talentName(id: Talent, better: boolean): string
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
local function figure(creature: C.Creature): boolean
    return creature >= C.creature.paladinA and creature < C.creature.paladinA + 18
end

local function leads(stack: W.Stack): boolean
    return stack.slot == C.row.none and stack.owner ~= nil and enabled() and figure(stack.creature)
        and stack:is(C.trait.unique)
end

local function stack(battle: W.Battle, side: C.Side): W.Stack?
    for _, one in ipairs(battle:stacks(side)) do
        if leads(one) then return one end
    end
    return nil
end

-- Its name in the tables of WoG, one for each hero.
local function name(hero: W.Hero): string
    local text = game:cell("znpc01.txt", hero.id, personalColumn.name)
    return if text then string.sub(text, 1, 31) else ""
end

return table.freeze({
    record = record, class = class, stat = stat, talent = talent, promotion = promotion, place = place, stone = stone,
    line = line, column = column, personalColumn = personalColumn,
    stats = stats, roles = roles,
    maxLevel = maxLevel, maxRank = maxRank, nextLevel = nextLevel,
    enabled = enabled, enhanced = enhanced, chosen = chosen, starts = starts, limit = limit,
    of = of, alive = alive, read = read, save = save, none = none, fresh = fresh, kept = kept,
    has = has, innate = innate, gifts = gifts, trained = trained, canStudy = canStudy, wearing = wearing,
    wearable = wearable, leads = leads, stack = stack, figure = figure, parents = parents, talentName = talentName, name = name,
})
