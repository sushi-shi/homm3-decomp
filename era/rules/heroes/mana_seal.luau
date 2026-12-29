--!strict
-- Mysticism locks a part of the other hero's spell points away until the
-- fight is over. What the hero spends meanwhile stays spent.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local mysticism = C.skill.mysticism

local sealed = State.hero("mana_seal.points")

-- One person hears of it, the one who came if two take part.
local function tell(hero: W.Hero, rival: W.Hero, text: string, picture: {number})
    for _, one in ipairs({hero, rival}) do
        local owner = one.owner
        if owner and owner:message(text, picture) then return end
    end
end

local function lock(hero: W.Hero, rival: W.Hero, first: W.Hero, second: W.Hero)
    local rank, mana = hero:skill(mysticism), rival.mana
    if rank < 1 or mana <= 0 then return end
    local points = mana - G.measure("power", mana, {rank = rank, high = mana})
    if points <= 0 then return end
    tell(first, second, T.mana_seal.sealed({hero = hero.name, mana = points, rival = rival.name}),
        {C.picture.skill, 3 * mysticism + 2 + rank})
    sealed:set(rival, points)
    rival.mana = mana - points
end

local function seal(e: E.ArmiesMeet, _: E.ArmiesMeetResult)
    local hero, rival = e.hero, e.rival
    if not hero or not rival then return end
    lock(hero, rival, hero, rival)
    lock(rival, hero, hero, rival)
end

local function free(hero: W.Hero?)
    if not hero then return end
    local points = sealed:get(hero)
    if points == 0 then return end
    hero.mana = math.min(32767, hero.mana + points)
    sealed:set(hero, 0)
end

local function release(e: E.ArmiesPart, _: E.ArmiesPartResult)
    free(e.hero)
    free(e.rival)
end

return table.freeze({seal = seal, release = release})
