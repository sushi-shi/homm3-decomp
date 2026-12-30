--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Combat = require("../api/combat")
local W = require("../api/world")
local State = require("../api/state")
local Origins = require("../heroes/hero_origins")
local words = T.mortal_heroes
local skill, unit, item = C.skill, C.creature, C.item

-- The kinds of `Hero.specialty` that a successor can have.
local SKILL, CREATURE, SUPPLY = C.specialty.secondarySkill, C.specialty.creature, C.specialty.resource
local SPELL, UPGRADE = C.specialty.spell, C.specialty.creatureUpgrade

-- What a new specialty is drawn from: whether the hero is between a fighter and
-- a mage, whether it is something else than a skill, whether it is one of the
-- rarer kind, and what it is about.
export type Draw = number
local draw = table.freeze({path = 1, alternate = 2, special = 3, subject = 4})
-- The four draws of a new specialty, a digit to the base 16 for each and a
-- one before them. They travel with the hero to the next map of a campaign.
-- Zero is a hero with a specialty of the game.
local drawn = State.career("reborn_heroes.draws") :: State.Saved<W.Hero, C.Saved>
local births = State.game("reborn_heroes.births")

-- A creature and its upgrade train into another one.
local promotions = {
    {from = unit.monk, into = unit.warZealot},
    {from = unit.apprenticeGremlin, into = unit.santaGremlin},
    {from = unit.stoneGolem, into = unit.goldGolem},
    {from = unit.zombie, into = unit.mummy},
    {from = unit.cavalier, into = unit.blackLord},
    {from = unit.unicorn, into = unit.nightmare},
    {from = unit.greenDragon, into = unit.diamondDragon},
    {from = unit.redDragon, into = unit.bloodDragon},
}

local function promotion(from: C.Creature): C.Creature?
    for _, row in ipairs(promotions) do
        if row.from == from then return row.into end
    end
    return nil
end

local crafts = {
    {skill.archery, skill.offense, skill.defense, skill.firstAid},
    {skill.logistics, skill.navigation, skill.eagleEye, skill.estates},
    {skill.mysticism, skill.intelligence, skill.sorcery, skill.magicResistance},
}
local spells: {C.Spell} = {
    C.spell.magicBolt, C.spell.iceRay, C.spell.lightningBolt, C.spell.frostRing, C.spell.spontaneousCombustion,
    C.spell.meteorShower, C.spell.fireblast, C.spell.decay, C.spell.chainLightning, C.spell.firestorm,
    C.spell.sacredBreath
}

-- What a successor is.
export type Calling = number
local calling = table.freeze({fighter = -1, between = 0, mage = 1})
-- The curses of a mage, which have the numbers of adventure spells.
export type Affliction = number
local affliction = table.freeze({halfAttack = 0, halfDefense = 1, leastDamage = 2, halfSpeed = 3})

-- `subject` is a skill, a creature, a resource, a spell or a curse, by the
-- kind of the specialty. A curse teaches no spell.
type Talent = {
    path: Calling, kind: C.Specialty, subject: C.Id, other: C.Creature, into: C.Creature,
    spell: C.Spell, draws: {C.Amount}, primary: {number},
}

local function talent(path: Calling, kind: C.Specialty, subject: C.Id, draws: {C.Amount}, primary: {number}): Talent
    return {path = path, kind = kind, subject = subject, other = unit.none, into = unit.none, spell = C.spell.none,
        draws = draws, primary = primary}
end

local function banned(id: C.Skill): boolean
    local kind = W.game:skill(id)
    return kind == nil or kind.banned
end

-- One attempt, with new draws or those of an earlier map. Nothing if this
-- map has no such skill, spell or creature.
local function draft(faction: C.Faction, mage: boolean, kept: {C.Amount}?): Talent?
    local legal = true
    local draws = {0, 0, 0, 0}
    local function pick(slot: Draw, maximum: C.Amount): C.Amount
        local value: C.Amount = if kept then kept[slot] else G.roll(0, maximum)
        if value > maximum then
            legal = false
            return 0
        end
        draws[slot] = value
        return value
    end

    local necropolis = faction == C.faction.necropolis
    local path: Calling = if pick(draw.path, 2) == 2 then calling.between
        elseif mage then calling.mage else calling.fighter
    local primary = {0, 0, 0, 0}
    if not kept then
        for i = 1, 2 do primary[i] = G.roll(1, 2) - path end
        for i = 3, 4 do primary[i] = G.roll(2, 3) + path end
    end
    local alternate = pick(draw.alternate, 1) == 1
    local special = pick(draw.special, 1) == 1
    local result: Talent
    if not alternate then
        local id = crafts[path + 2][pick(draw.subject, 3) + 1]
        if id == skill.firstAid and necropolis then id = skill.necromancy end
        if id == skill.navigation and banned(id) then id = skill.logistics end
        if banned(id) then legal = false end
        result = talent(path, SKILL, id, draws, primary)
    elseif path < calling.between then
        local level = pick(draw.subject, 7) + 1
        if level == 8 then
            result = talent(path, CREATURE, unit.ballista, draws, primary)
        else
            local recruit = W.game.rules:bred(faction, level - 1)
            if not recruit then return nil end
            local into = promotion(recruit.id)
            result = talent(path, CREATURE, recruit.id, draws, primary)
            if special and into and (W.game:creature(unit.dracolich) or Combat.original(into)) then
                result.kind, result.other, result.into = UPGRADE, recruit.id + 1, into
            end
        end
    elseif path == calling.between then
        result = talent(path, SUPPLY, pick(draw.subject, C.resource.gold), draws, primary)
    else
        local index = pick(draw.subject, 10)
        if special and index >= 7 then
            result = talent(path, SPELL, index - 7, draws, primary)
        else
            local id: C.Spell = if index == 10 and necropolis then C.spell.deathRipple else spells[index + 1]
            local spell = W.game:spell(id)
            if not spell or spell.banned then legal = false end
            result = talent(path, SPELL, id, draws, primary)
            result.spell = id
        end
    end
    return if legal then result else nil
end

local function same(hero: W.Hero, new: Talent): boolean
    return hero.specialty == new.kind and hero.specialtySubject == (if new.kind == UPGRADE then new.into else new.subject)
end

-- After too many failed attempts the hero brings gold every day.
local function reserve(resource: C.Resource): Talent
    return talent(calling.between, SUPPLY, resource, {2, 1, 0, resource}, {1, 1, 2, 2})
end

local function machine(new: Talent): C.Item
    if new.kind == SKILL and new.subject == skill.firstAid then return item.firstAidTent end
    return if new.kind == CREATURE and new.subject == unit.ballista then item.ballista else item.none
end

-- The words for the specialty ask for the draws, so they are saved first.
local function grant(hero: W.Hero, new: Talent)
    local packed = 1
    for slot = 4, 1, -1 do packed = packed * 16 + new.draws[slot] end
    drawn:set(hero, packed)
    hero:specialize(new.kind, new.subject, new.other, new.into)
    if new.spell >= 0 then hero:teach(new.spell) end
    if machine(new) >= 0 then hero:equip(machine(new)) end
end

local prefixes = {"Al", "Bel", "Cor", "Da", "El", "Fen", "Gal", "Hal", "Is", "Jen", "Kal", "Lor", "Mor", "Nor", "Or", "Ren"}
local endings = {"rin", "dan", "ia", "tha", "ron", "wen", "iel", "os", "ra", "is", "na", "or", "tar", "eth", "ian", "yn"}

local function called(hero: number, birth: number): string
    local index = birth + 37 * hero
    local name = prefixes[index % #prefixes + 1] .. endings[index // #prefixes % #endings + 1]
    return name .. " " .. tostring(birth % 10000)
end

local extras = {
    {skill.leadership, skill.luck, skill.siegeBallistics, skill.battlefieldBallistics, skill.defense, skill.firstAid},
    {skill.pathfinding, skill.logistics, skill.scouting, skill.diplomacy, skill.eagleEye, skill.magicScholar, skill.learning},
    {skill.wisdom, skill.mysticism, skill.intelligence, skill.sorcery, skill.magicResistance},
}

local function firstSkill(new: Talent): C.Skill
    if new.kind == SUPPLY then return skill.estates end
    if new.kind == SPELL then
        local spell = W.game:spell(new.subject)
        local schools = if spell then spell.schools else 0
        if bit32.btest(schools, C.school.water) then return skill.schoolOfWaterMagic end
        if bit32.btest(schools, C.school.earth) then return skill.schoolOfEarthMagic end
        if bit32.btest(schools, C.school.fire) then return skill.schoolOfFireMagic end
        if bit32.btest(schools, C.school.air) then return skill.schoolOfAirMagic end
        return skill.diplomacy
    end
    local troop = W.game:creature(new.subject)
    if troop and troop:is(C.trait.shootingArmy) then return skill.archery end
    if troop and troop:is(C.trait.flyingArmy) then return skill.battleTactics end
    return skill.offense
end

-- The skills in the order the hero learns them, all at one rank.
local function lessons(faction: C.Faction, new: Talent): ({C.Skill}, C.Mastery)
    if new.kind == SKILL then return {new.subject}, C.mastery.advanced end
    local learned: {number}, choices: {number} = {}, {}
    local first = firstSkill(new)
    if not banned(first) then table.insert(learned, first) end
    for _, candidate in ipairs(extras[new.path + 2]) do
        local id = candidate
        if faction == C.faction.necropolis and (id == skill.leadership or id == skill.wisdom) then
            id = skill.necromancy
        end
        if not banned(id) and id ~= learned[1] then table.insert(choices, id) end
    end
    if #choices > 0 then table.insert(learned, choices[G.roll(1, #choices)]) end
    return learned, C.mastery.basic
end

-- A successor with another name and specialty takes the place of a hero who
-- serves nobody.
local function renew(hero: W.Hero): boolean
    if hero.owner then return false end
    local faction = Origins.home(hero)
    local found: Talent? = nil
    for _ = 1, 64 do
        local new = draft(faction, Origins.magician(hero), nil)
        if new and not same(hero, new) then
            found = new
            break
        end
    end
    local new = found or reserve(C.resource.gold)
    if same(hero, new) then new = reserve(C.resource.wood) end
    local learned, rank = lessons(faction, new)
    if not hero:renew() then return false end

    local birth = if births:get() == 2147483647 then 1 else births:get() + 1
    births:set(birth)
    hero:rename(called(hero.id, birth))
    for stat = C.primary.attack, C.primary.knowledge do hero:setPrimary(stat, new.primary[stat + 1]) end
    grant(hero, new)
    if new.path == calling.mage then hero.book = true end
    for _, id in ipairs(learned) do hero:setSkill(id, rank) end
    hero:rest()
    hero.mana = math.min(32767, hero.maxMana)
    return true
end

-- Outlaws are successors too. Only Mortal Heroes lets a beaten hero go.
local function beaten(e: E.HeroFought, _: E.HeroFoughtResult)
    if G.enabled("mortal_heroes") then renew(e.hero) end
end

-- The next map of a campaign can forbid what a specialty is about.
local function arrive(_: E.MapPrepared, _r: E.MapPreparedResult)
    if not W.game.campaign then return end
    for _, hero in ipairs(W.game.heroes) do
        local packed = drawn:get(hero)
        if packed == 0 then continue end
        local kept: {number} = {}
        for slot = 1, 4 do kept[slot] = bit32.extract(packed, 4 * (slot - 1), 4) end
        local faction, mage = Origins.home(hero), Origins.magician(hero)
        local new = draft(faction, mage, kept)
        for _ = 1, 63 do new = new or draft(faction, mage, nil) end
        local granted = new or reserve(C.resource.gold)
        if not same(hero, granted) then
            grant(hero, granted)
            continue
        end
        if granted.spell >= 0 and not hero:knows(granted.spell) then hero:teach(granted.spell) end
        if machine(granted) >= 0 and not hero:wears(machine(granted)) then hero:equip(machine(granted)) end
    end
end

-- ------------------------------------------------- what a specialty does

local function spellDamage(base: number, level: number): number
    return G.measure("power", base, {level = math.max(0, level)})
end

local curses = {
    {text = words.attackCurse, notice = words.attackNotice, sound = "WEAKNESS.82m", effect = C.effect.weakness},
    {text = words.defenseCurse, notice = words.defenseNotice, sound = "DISRUPTR.82m", effect = C.effect.disruptiveRayBurst},
    {text = words.damageCurse, notice = words.damageNotice, sound = "CURSE.82m", effect = C.effect.curse},
    {text = words.speedCurse, notice = words.speedNotice, sound = "MUCKMIRE.82m", effect = C.effect.muckAndMire},
}

-- The spell of a successor's specialty, -1 for any other hero.
local function mastered(hero: W.Hero?): C.Spell
    if not hero or hero.specialty ~= SPELL or drawn:get(hero) == 0 then return C.spell.none end
    return hero.specialtySubject
end

local function describe(e: E.HeroText, r: E.HeroTextResult)
    local hero = e.hero
    if drawn:get(hero) == 0 then return end
    local kind, subject = hero.specialty, hero.specialtySubject
    local detail = ""
    if kind == SKILL then
        detail = words.skill({skill = r.title})
    elseif kind == CREATURE then
        detail = words.creature({troops = r.title})
    elseif kind == SUPPLY then
        detail = words.income({resource = r.title, amount = if subject == C.resource.gold then 350 else 1})
    elseif kind == UPGRADE then
        for _, row in ipairs(promotions) do
            local first, second = W.game:creature(row.from), W.game:creature(row.from + 1)
            if row.into == subject and first and second then
                detail = words.upgrade({first = first.plural, second = second.plural, troops = r.title})
            end
        end
    elseif subject < #curses then
        r.title = words.aura()
        detail = curses[subject + 1].text()
    else
        detail = words.spell({spell = r.title, bonus = spellDamage(100, 1) - 100})
    end
    r.text = words.specialty({title = r.title, detail = detail})
end

-- Halve a number of the stack, or bring its damage down to the least.
local function weaken(stack: W.Stack, curse: Affliction): boolean
    if curse == affliction.halfAttack and stack.attack > 0 then
        stack.attack //= 2
    elseif curse == affliction.halfDefense and stack.defense > 0 then
        stack.defense //= 2
    elseif curse == affliction.leastDamage and stack.maxDamage ~= stack.minDamage then
        stack.maxDamage = stack.minDamage
    elseif curse == affliction.halfSpeed and stack.speed >= 2 then
        stack.speed //= 2
    else
        return false
    end
    return true
end

local function aura(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle = e.battle
    if battle.round ~= 1 then return end
    for source = 0, 1 do
        local hero = battle:hero(source)
        local curse = mastered(hero)
        if not hero or curse < 0 or curse >= #curses then continue end
        local affected: {number} = {}
        for side = 0, 1 do
            for _, stack in ipairs(battle:stacks(side)) do
                if stack.alive and stack.creature ~= unit.arrowTower and weaken(stack, curse) then
                    table.insert(affected, stack.id)
                end
            end
        end
        if #affected == 0 or battle.quick then continue end
        local news = curses[curse + 1]
        W.ui:log(news.notice({hero = hero.name}))
        W.ui:sound(news.sound)
        battle:show(news.effect, affected)
    end
end

local function amplify(e: E.Damaging, r: E.DamagingResult)
    local hero = e.hero
    if hero and r.amount > 0 and e.spell >= #curses and mastered(hero) == e.spell then
        r.amount = spellDamage(r.amount, hero.level)
    end
end

return table.freeze({
    renew = renew, mastered = mastered, beaten = beaten, arrive = arrive, describe = describe, aura = aura, amplify = amplify,
})
