--!strict
-- A shrine refreshes one hero a day, after its lesson.
local C = require("../api/catalog")
local E = require("../api/events")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").mana_shrines

local limits: {[C.Object]: number} = {[C.object.shrine1] = 5, [C.object.shrine2] = 10, [C.object.shrine3] = 15}
-- The day on which a shrine gave its spell points last.
local spent = State.object("mana_shrines.day")

local function refill(hero: W.Hero, shrine: W.Object): number
    local limit = limits[shrine.site] or 0
    if limit == 0 or spent:get(shrine) == W.game.day then return 0 end
    return math.clamp(hero.maxMana - math.max(0, hero.mana), 0, limit)
end

local function visit(e: E.Visited, _: E.VisitedResult)
    local hero, shrine = e.hero, e.object
    if not hero or not shrine then return end
    local mana = refill(hero, shrine)
    if mana == 0 then return end
    if e.human then
        local offer = {shrine = shrine.name, limit = limits[shrine.site] or 0, mana = mana}
        if not W.ui:ask(words.offer(offer)) then return end
    end
    spent:set(shrine, W.game.day)
    hero.mana = math.max(0, hero.mana) + mana
end

local function weigh(e: E.Weighing, r: E.WeighingResult)
    local hero, shrine = e.hero, e.object
    if not hero or not shrine then return end
    local mana = refill(hero, shrine)
    if mana > 0 then r.value = math.max(0, r.value) + 25 * mana end
end

return table.freeze({visit = visit, weigh = weigh})
