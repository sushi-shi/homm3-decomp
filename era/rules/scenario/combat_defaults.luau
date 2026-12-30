--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")

local function creature(_: E.Configuring, _r: E.ConfiguringResult)
    local dragon = W.game:creature(C.creature.darknessDragon)
    if dragon then dragon:grant(C.trait.returns, true) end
end

-- Several tents heal together. Medicine works out the whole range itself.
local function tents(e: E.HeroNumber, r: E.HeroNumberResult)
    if e.amount > 1 and not G.enabled("medicine") then
        r.value = math.min(1000000, r.value * e.amount)
    end
end

local function auras(_: E.Configuring, _r: E.ConfiguringResult)
    local rules = W.game.rules
    rules:aura(C.creature.supremeArchangel, "morale", 1)
    rules:aura(C.creature.hellBaron, "enemyLuck", 1)
end

local function rematch(e: E.BattleEnded, _r: E.BattleEndedResult)
    e.battle:offerRematch()
end

-- Two people always fight by hand.
local function opening(e: E.Engaging, r: E.EngagingResult)
    if e.people > 0 then r.mode = if e.tutorial or e.people == 2 then "manual" else e.preference end
end

-- The Necropolis does not teach Resurrection. A replacement of the whole
-- spell table comes after this.
local function guild(_: E.Configuring, _r: E.ConfiguringResult)
    local resurrection = W.game:spell(C.spell.resurrection)
    if resurrection then resurrection:setOdds(C.faction.necropolis, 0) end
end

return table.freeze({
    creature = creature, tents = tents, auras = auras, opening = opening, rematch = rematch,
    guild = guild,
})
