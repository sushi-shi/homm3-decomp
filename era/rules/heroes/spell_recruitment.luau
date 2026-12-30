--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local Spells = require("./hero_spells")
local spell, skill = C.spell, C.skill

-- The week in which a hero last called allies, for all four schools.
local called = State.hero("summon_elementals.week")

local function allow(_: E.Configuring, _r: E.ConfiguringResult)
    for id = C.spell.summonFireElemental, C.spell.summonAirElemental do
        local one = W.game:spell(id)
        if one then one.adventure = true end
    end
end

-- Permanent allies cost ten times the price in battle.
local function price(e: E.SpellNumber, r: E.SpellNumberResult)
    if e.what == "cost" and Spells.elemental(assert(e.spell).id) then r.value = G.measure("cost", r.value) end
end

local function week(): number
    return (W.game.day - 1) // 7 + 1
end

type Allies = {read unit: C.Creature, read count: number, read cost: number, read fits: boolean}

local function allies(hero: W.Hero, id: C.Spell): Allies?
    local found = hero:summons(id)
    if #found < 2 then return nil end
    local unit = found[1]
    return {
        unit = unit, count = found[2], cost = hero:spellCost(id),
        fits = #hero.army.troops < 7 or hero.army:count(unit) > 0,
    }
end

local function recruit(hero: W.Hero, group: Allies): boolean
    if not hero.army:add(group.unit, group.count) then return false end
    hero.mana -= group.cost
    called:set(hero, week())
    return true
end

local function summon(e: E.SpellCasting, r: E.SpellCastingResult)
    local hero, id = assert(e.hero), assert(e.spell).id
    if not Spells.elemental(id) then return end
    r.handled = true
    local text = T.summon_elementals
    if hero.cursedGround then
        W.ui:message(text.cursed())
        return
    elseif called:get(hero) == week() then
        W.ui:message(text.used())
        return
    end
    local group = allies(hero, id)
    if not group then return end
    if not group.fits then
        W.ui:message(text.noRoom())
    elseif hero.mana < group.cost then
        W.ui:message(text.noMana())
    elseif hero:canCast(id) and recruit(hero, group) then
        W.ui:sound("SUMNELM.wav")
    end
end

-- Terrain can qualify a spell. Prefer the highest learned school,
-- breaking ties in Earth, Fire, Water, Air order.
local schools = {
    {spell = spell.summonEarthElemental, skill = skill.schoolOfEarthMagic}, {spell = spell.summonFireElemental, skill = skill.schoolOfFireMagic},
    {spell = spell.summonWaterElemental, skill = skill.schoolOfWaterMagic}, {spell = spell.summonAirElemental, skill = skill.schoolOfAirMagic},
}

local function dusk(e: E.TurnEnded, _: E.TurnEndedResult)
    local player = assert(e.player)
    if player.human then return end
    for _, hero in ipairs(player.allHeroes) do
        if not hero.square or hero.cursedGround or called:get(hero) == week() then continue end
        local best: Allies? = nil
        local rank = C.mastery.invalid
        for _, school in ipairs(schools) do
            if hero:mastery(school.spell) ~= C.mastery.expert or not hero:canCast(school.spell) then continue end
            local group = allies(hero, school.spell)
            if group and group.fits and group.cost <= hero.mana and hero:skill(school.skill) > rank then
                best, rank = group, hero:skill(school.skill)
            end
        end
        if best then recruit(hero, best) end
    end
end

return table.freeze({allow = allow, price = price, summon = summon, dusk = dusk})
