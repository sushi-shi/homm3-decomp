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
    if rank < C.mastery.basic or mana <= 0 then return end
    local points = mana - G.measure("power", mana, {rank = rank, high = mana})
    if points <= 0 then return end
    tell(first, second, T.mana_seal.sealed({hero = hero.name, mana = points, rival = rival.name}),
        {C.picture.secondarySkill, 3 * mysticism + 2 + rank})
    if not rival.guest then sealed:set(rival, points) end
    rival.mana = mana - points
end

-- The defender hears of the fight last, so both leaders are known.
local function seal(e: E.HeroFights, _: E.HeroFightsResult)
    local attacker, defender = e.opponent, e.hero
    if not attacker then return end
    lock(attacker, defender, attacker, defender)
    lock(defender, attacker, attacker, defender)
end

-- A beaten hero has left the map by then, and the game has filled the spell
-- points up for whoever hires the hero next. One who escaped keeps the own.
local function release(e: E.HeroFought, _: E.HeroFoughtResult)
    local hero = e.hero
    local points = sealed:get(hero)
    if points == 0 then return end
    sealed:set(hero, 0)
    if e.won or e.escaped then hero.mana = math.min(32767, hero.mana + points) end
end

return table.freeze({seal = seal, release = release})
