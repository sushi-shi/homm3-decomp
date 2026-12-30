--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local Site = require("../api/site")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").magic_mushrooms

-- The day a hero's borrowed mastery ends, always a Monday, by school.
local ends: {[C.Skill]: State.Saved<W.Hero>} = {
    [C.skill.schoolOfAirMagic] = State.hero("magic_mushrooms.air"),
    [C.skill.schoolOfWaterMagic] = State.hero("magic_mushrooms.water"),
    [C.skill.schoolOfEarthMagic] = State.hero("magic_mushrooms.earth"),
    [C.skill.schoolOfFireMagic] = State.hero("magic_mushrooms.fire"),
}

local function active(hero: W.Hero, school: C.Skill): boolean
    return ends[school]:get(hero) > W.game.day
end

local function worth(hero: W.Hero, _: W.Object): number
    return if hero.book then 800 else 0
end

local function mushroom(
    subtype: Site.Landmark, school: C.Skill, name: () -> string, hint: () -> string
): Site.Building
    local function spent(hero: W.Hero, _: W.Object): string?
        return if active(hero, school) then words.active() else nil
    end

    local function visit(hero: W.Hero, _: W.Object, _: W.Player): boolean
        if active(hero, school) then return Site.refuse(words.stillActive()) end
        if hero:skill(school) >= 3 then return Site.refuse(words.alreadyExpert()) end
        local monday = Site.week() * 7 + 1
        ends[school]:set(hero, monday)
        W.ui:message(words.learned({day = monday, school = G.name("skill", school)}),
            {C.picture.secondarySkill, 3 * school + 5})
        return true
    end

    return {subtype = subtype, name = name, hint = hint, spent = spent, worth = worth, visit = visit}
end

-- The hero casts from the school like an expert and learns nothing.
local function cast(e: E.HeroNumber, r: E.HeroNumberResult)
    if r.value < 3 and e.hero and ends[e.id] and active(e.hero, e.id) then r.value = 3 end
end

local site = Site.define("magic_mushrooms", {
    mushroom(Site.landmark.airMushroom, C.skill.schoolOfAirMagic, words.airName, words.airHint),
    mushroom(Site.landmark.waterMushroom, C.skill.schoolOfWaterMagic, words.waterName, words.waterHint),
    mushroom(Site.landmark.earthMushroom, C.skill.schoolOfEarthMagic, words.earthName, words.earthHint),
    mushroom(Site.landmark.fireMushroom, C.skill.schoolOfFireMagic, words.fireName, words.fireHint),
})
return table.freeze({look = site.look, weigh = site.weigh, visit = site.visit, cast = cast})
