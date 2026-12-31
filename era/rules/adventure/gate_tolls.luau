--!strict
-- Whoever goes through a gate or a monolith pays 100 gold for every week that
-- has begun.
local C = require("../api/catalog")
local E = require("../api/events")
local W = require("../api/world")
local Tally = require("../economy/tally")
local words = require("../api/text").gate_tolls

local gold = C.resource.gold

local function tolled(gate: W.Object?): boolean
    return gate ~= nil and (gate.site == C.object.subterraneanGate or gate.site == C.object.twoWayMonolith)
end

local function price(hero: W.Hero): number
    return (100 - hero.bargain) * (1 + (W.game.day - 1) // 7)
end

local function poor(hero: W.Hero, owner: W.Player): boolean
    return owner:resource(gold) < price(hero)
end

-- The search for a way knows only the purse of the player on the move.
local function open(e: E.ObjectNumber, r: E.ObjectNumberResult)
    local hero, current = e.hero, W.game.current
    local owner = if hero then hero.owner else nil
    if not hero or not owner or not current or owner.color ~= current.color or not tolled(e.object) then return end
    if poor(hero, owner) then r.value = C.flag.no end
end

local function refuse(e: E.Visiting, r: E.VisitingResult)
    local hero = e.hero
    local owner = if hero then hero.owner else nil
    if not hero or not owner or not tolled(e.object) or not poor(hero, owner) then return end
    r.handled = true
    if e.human then W.ui:message(words.poor()) end
end

local function collect(e: E.Crossing, r: E.CrossingResult)
    local hero = e.hero
    local owner = hero.owner
    if r.refused or not owner or not tolled(e.object) then return end
    local toll = price(hero)
    if poor(hero, owner) then
        r.refused = true
        if e.human then W.ui:message(words.poor()) end
    elseif e.human and not W.ui:ask(words.toll({price = Tally.changes({[gold] = -toll})})) then
        r.refused = true
    elseif not owner:take(gold, toll) then
        r.refused = true
    end
end

return table.freeze({open = open, refuse = refuse, collect = collect})
