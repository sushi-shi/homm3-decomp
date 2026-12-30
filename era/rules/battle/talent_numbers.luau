--!strict
local C = require("../api/catalog")
local Combat = require("../api/combat")
local E = require("../api/events")
local G = require("../api/game")
local W = require("../api/world")
local Traits = require("./combat_traits")
local Lines = require("./rank_lines")
local Ranks = require("./stack_ranks")
local Training = require("./troop_training")
local Spells = require("../heroes/hero_spells")
local game, unit, spell, trait = W.game, C.creature, C.spell, C.trait

-- The numbers that creatures change by their nature, with their experience
-- or under a banner. A rule answers for the stack of the event.

-- Claws have already reduced the supplied defense. Compare their result
-- with the earned reduction applied to the full value, including Frenzy.
local function armor(e: E.StackNumber, r: E.StackNumberResult)
    local attacker = e.other
    if not attacker or Ranks.officer(attacker.creature) or e.base <= 0 then return end
    if attacker.creature == unit.ghostBehemoth then
        r.value = 0
        return
    end
    local f, full = Ranks.of(attacker), e.base
    if attacker.creature == unit.youngBehemoth then
        full = Lines.truncate(full + e.stack.defense * 0.4)
    elseif attacker.creature == unit.ancientBehemoth then
        full = Lines.truncate(full + e.stack.defense * 0.8)
    end
    local flat = if f.order == Training.order.piercing then 25 else 0
    local percent = flat
    for _, line in ipairs(f.lines) do
        if line.kind == "b" then
            percent = math.min(100, flat + math.max(0, Lines.modify(0, line, f.rank)))
            break
        end
    end
    r.value = math.min(r.value, Lines.truncate(full * (100 - percent) / 100))
end

local function angels(id: C.Creature): boolean
    return id == unit.angel or id == unit.archangel or id == unit.supremeArchangel
end

local function devils(id: C.Creature): boolean
    return id == unit.devil or id == unit.archDevil or id == unit.hellBaron
end

local function rivals(attacker: C.Creature, enemy: C.Creature): boolean
    if angels(attacker) then return devils(enemy) end
    if devils(attacker) then return angels(enemy) end
    if attacker == unit.blackDragon or attacker == unit.darknessDragon then
        return enemy == unit.greaterTitan or enemy == unit.lordOfThunder
    elseif attacker == unit.greaterTitan or attacker == unit.lordOfThunder then
        return enemy == unit.blackDragon or enemy == unit.darknessDragon
    end
    return false
end

local function hatred(e: E.StackNumber, r: E.StackNumberResult)
    local enemy = e.other
    if not enemy then return end
    if rivals(e.stack.creature, enemy.creature) then r.value = 50 end
    local f = Ranks.of(e.stack)
    for _, line in ipairs(f.lines) do
        if line.kind == "h" and line.detail == enemy.creature then
            -- An explicit matchup overrides even natural hatred.
            local level = Lines.at(line, f.rank)
            r.value = (if level > 200 then 200 - level else level) * 10
        end
    end
end

local function stare(e: E.StackNumber, r: E.StackNumberResult)
    local f = Ranks.of(e.stack)
    local percent = Lines.truncate(Lines.rate(f.lines, f.rank, "E", 0))
    if percent ~= 0 then r.value = percent end
end

local function doubleBlow(e: E.StackNumber, r: E.StackNumberResult)
    local f = Ranks.of(e.stack)
    r.value = math.clamp(Lines.truncate(Lines.rate(f.lines, f.rank, "e", r.value)), 0, 100)
end

local function parry(e: E.StackNumber, r: E.StackNumberResult)
    local f = Ranks.of(e.stack)
    r.value = Lines.truncate(Lines.rate(f.lines, f.rank, "d", r.value))
end

-- Some strike back a number of times that nothing else changes.
local function answers(e: E.StackNumber, r: E.StackNumberResult)
    local id = e.stack.creature
    if id == unit.ghostBehemoth then
        r.value = 2
    elseif Combat.emissary(id) then
        r.value = 0
    end
end

-- -------------------------------------------------------------- magic

-- Lowercase school wards also stop helpful magic. The digit ranges
-- give maximum spell levels, separately for hostile and all casters.
local schools: {[string]: C.School} = {a = C.school.air, f = C.school.fire, w = C.school.water, e = C.school.earth}
local wards: {[string]: {C.Spell}} = {
    C = {spell.iceRay, spell.frostRing},
    L = {spell.lightningBolt, spell.chainLightning, spell.titansLightningBolt},
    R = {spell.firestorm},
    M = {spell.meteorShower},
    I = {spell.decay},
    B = {spell.blind},
    K = {spell.berserk},
    H = {spell.hypnotize},
    S = {spell.muckAndMire},
    O = {spell.fireWall, spell.spontaneousCombustion, spell.landMine, spell.firestorm, spell.fireShield, spell.fireblast},
    m = {spell.blind, spell.berserk, spell.sorrow, spell.hypnotize, spell.forgetfulness},
}

-- What the ward against direct damage holds off: every spell that strikes, but
-- not Death Ripple and Destroy Undead, which spare some kinds of troops.
local function directDamage(id: C.Spell): boolean
    return Spells.strike(id) and id ~= spell.deathRipple and id ~= spell.sacredBreath
end

local function protected(code: number, id: C.Spell, friendly: boolean): boolean
    local magic = game:spell(id)
    if not magic then return false end
    if code >= string.byte("6") and code <= string.byte(":") then return magic.level <= code - string.byte("5") end
    local key = string.char(code)
    local lower = string.lower(key)
    local school = schools[lower]
    if school then return (key == lower or not friendly) and bit32.band(magic.schools, school) ~= 0 end
    if friendly then return false end
    if code >= string.byte("1") and code <= string.byte("5") then return magic.level <= code - string.byte("0") end
    if key == "D" then return directDamage(id) end
    local group = wards[key]
    return group ~= nil and table.find(group, id) ~= nil
end

-- The percentage of a spell that a stack resists.
local function resistance(e: E.StackNumber, r: E.StackNumberResult)
    local f = Ranks.of(e.stack)
    if f.rank < 0 then return end
    if not e.friendly then r.value = Lines.truncate(Lines.rate(f.lines, f.rank, "W", r.value)) end
    for _, line in ipairs(f.lines) do
        if line.kind ~= "w" or Lines.at(line, f.rank) :: Lines.Grant ~= Lines.grant.yes then continue end
        if e.friendly and line.detail == string.byte("0") then
            r.value = 0
        elseif protected(line.detail, e.spell, e.friendly) then
            r.value = 100
        end
    end
end

-- Who can keep the spells on it from being dispelled.
local function preserve(e: E.StackNumber, r: E.StackNumberResult)
    local f = Ranks.of(e.stack)
    for _, line in ipairs(f.lines) do
        if line.kind ~= "w" or Lines.at(line, f.rank) :: Lines.Grant ~= Lines.grant.yes then continue end
        local key = string.char(line.detail)
        if (e.spell == spell.dispel and (key == "P" or (key == "p" and not e.friendly)))
            or (e.spell == spell.dispelHelpful and key == "N") then
            r.value = C.flag.yes
            return
        end
    end
end

-- What is left of the damage of a spell. `base` is the whole of it, and an
-- earned shield takes the place of the creature's own resistance.
local function shield(e: E.StackNumber, r: E.StackNumberResult)
    local f, absorb = Ranks.of(e.stack), nil :: number?
    for _, line in ipairs(f.lines) do
        if e.spell == spell.fireShield and line.kind == "w" and Lines.at(line, f.rank) :: Lines.Grant == Lines.grant.yes
            and string.find("9:45ODFf", string.char(line.detail), 1, true) then
            r.value = 0
            return
        end
        if line.kind == "g" and absorb == nil then absorb = Lines.at(line, f.rank) end
    end
    if absorb ~= nil then r.value = math.max(0, Lines.truncate(e.base * (1 - absorb / 100))) end
end

-- The Mages of a hero make spells cheaper, and their experience more so. The
-- best stack counts.
local function discount(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero = e.hero
    if not hero or not Ranks.lasting() then return end
    for _, troop in ipairs(hero.army.troops) do
        local rank = Ranks.rankOf(troop.creature, Training.experience:get(troop))
        local mage = troop.creature == unit.mage or troop.creature == unit.archMage
        local value = if mage then 2 else 0
        for _, line in ipairs(Lines.of(troop.creature)) do
            if line.kind ~= "C" then continue end
            value = Lines.modify(value, line, rank)
            r.value = math.max(r.value, Lines.truncate(value))
        end
    end
end

-- ------------------------------------------------------------- healing

local function strongest(): number
    local total = 0
    for faction = 0, 8 do
        local best = game.rules:bred(faction, C.townDwelling.upgraded7)
        if best then total += best.health end
    end
    return total
end

-- Natural regeneration and the Elixir share one allowance. Rank healing
-- adds a second amount, even for creatures without innate regeneration.
local function regenerate(e: E.Regenerating, r: E.RegeneratingResult)
    local stack = e.stack
    if r.amount > 0 or stack.creature == unit.hellHydra then
        r.amount = math.max(strongest() * 40 // 900, stack.health // 5)
    end
    local f = Ranks.of(stack)
    for _, line in ipairs(f.lines) do
        if line.kind ~= "r" then continue end
        if G.roll(1, 100) <= line.detail :: C.Amount then r.amount += Lines.at(line, f.rank) end
        break
    end
end

-- ------------------------------------------------------------ abilities

-- What a stack can do at all. The engine asks for these traits where a
-- creature of the game has the ability by its nature.
local granted: {{letter: string, what: C.Trait}} = {
    {letter = "c", what = trait.charge}, {letter = "s", what = trait.closeShot}, {letter = "m", what = trait.cheerful},
    {letter = "u", what = trait.shelter}, {letter = "r", what = trait.reborn},
}
-- The creatures that WoG added at first, from the Supreme Archangel to the last
-- Commander. The five that came later, from the Sylvan Centaur on, do fear.
local function fearless(id: C.Creature): boolean
    return id >= unit.supremeArchangel and id <= unit.astralSpiritD
end
local function abilities(stack: W.Stack)
    local f, id = Ranks.of(stack), stack.creature
    stack:mark(trait.fearless, fearless(id)
        or Lines.flag(f.lines, f.rank, "f") == Lines.grant.yes)
    stack:mark(trait.fearsome, id == unit.hellBaron or id == unit.darknessDragon
        or Lines.truncate(Lines.rate(f.lines, f.rank, "F", 0)) ~= 0)
    stack:mark(trait.returns, Lines.flag(f.lines, f.rank, "b") ~= Lines.grant.no)
    stack:mark(trait.farShot, Lines.rate(f.lines, f.rank, "i", 0) > 0.5)
    stack:mark(trait.overWalls, Lines.truncate(Lines.rate(f.lines, f.rank, "o", 0)) ~= 0)
    for _, gift in ipairs(granted) do stack:mark(gift.what, Lines.flag(f.lines, f.rank, gift.letter) == Lines.grant.yes) end
end

local function formed(e: E.StackFormed, _: E.StackFormedResult)
    Traits.arm(e.stack)
    abilities(e.stack)
end

local function entered(e: E.StackEntered, _: E.StackEnteredResult)
    Traits.arm(e.stack)
    abilities(e.stack)
end

return table.freeze({
    armor = armor, hatred = hatred, stare = stare, doubleBlow = doubleBlow, parry = parry, answers = answers,
    resistance = resistance, preserve = preserve, shield = shield, discount = discount, regenerate = regenerate,
    abilities = abilities, formed = formed, entered = entered,
})
