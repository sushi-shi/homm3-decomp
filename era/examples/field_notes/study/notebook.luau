--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").field_notes

local goal, mana, march = 5, 10, 100
local practice = State.hero("field_notes.practice")
local graduated = State.hero("field_notes.graduated")

-- Only a hero of the map with Wisdom keeps a notebook, and only one.
local function writes(hero: W.Hero): boolean
    return not hero.guest and hero:skill(C.skill.wisdom) > 0 and not graduated:on(hero)
end

local function graduate(hero: W.Hero)
    if practice:get(hero) < goal or graduated:on(hero) then return end
    graduated:mark(hero, true)
    hero:improve(C.primary.knowledge, 1)
    local owner = hero.owner
    if owner then owner:message(words.graduated({hero = hero.name})) end
end

-- A spell of the hero or of the hero's troops.
local function cast(e: E.SpellCast, _: E.SpellCastResult)
    local hero = e.battle:hero(e.side)
    if (e.caster == "hero" or e.caster == "creature") and hero and writes(hero) then
        practice:set(hero, practice:get(hero) + 1)
    end
end

local function settle(e: E.HeroFought, _: E.HeroFoughtResult)
    if writes(e.hero) then graduate(e.hero) end
end

local function ready(hero: W.Hero): boolean
    return writes(hero) and hero.mana >= mana and hero.movement >= march
end

local function offer(e: E.HeroServices, r: E.HeroServicesResult)
    if e.hero and ready(e.hero) then r.title = words.study() end
end

local function study(e: E.ServiceChosen, _: E.ServiceChosenResult)
    local hero = e.hero
    if not hero or not ready(hero) then return end
    if not W.ui:ask(words.offer({hero = hero.name, points = practice:get(hero), goal = goal})) then return end
    hero.mana -= mana
    hero.movement -= march
    practice:set(hero, practice:get(hero) + 1)
    graduate(hero)
end

return table.freeze({cast = cast, settle = settle, offer = offer, study = study})
