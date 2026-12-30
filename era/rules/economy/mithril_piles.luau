--!strict
-- Piles and fires with Mithril. Every game can have some: the author of a map
-- puts them there, and a Living Skull leaves its price behind. Where Mithril is
-- of no use, a pile turns out to be something else when a hero picks it up.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local W = require("../api/world")
local goods = C.resource

-- What a bar is worth to the computer, in gold.
local price = 500

local function find(e: E.Taking, _: E.TakingResult)
    local pile = e.object
    if G.enabled("mithril") or not pile or pile.site ~= C.object.resource or pile.resource ~= goods.mithril then return end
    local bars = pile.amount
    local kind = G.roll(goods.mercury, goods.gems)
    -- Nobody finds ore. Sulfur comes twice as often in its place.
    pile:fill(if kind == goods.ore then goods.sulfur else kind, bars)
end

local function weigh(e: E.Weighing, r: E.WeighingResult)
    local hero, pile = e.hero, e.object
    local owner = if hero then hero.owner else nil
    if not pile or not owner or (pile.site ~= C.object.resource and pile.site ~= C.object.campfire)
        or pile.resource ~= goods.mithril then return end
    local worth = price * owner:worth(goods.gold)
    if not G.enabled("mithril") then
        if pile.site == C.object.campfire then return end
        worth = (owner:worth(goods.mercury) + 2 * owner:worth(goods.sulfur) + owner:worth(goods.crystal)
            + owner:worth(goods.gems)) // 5
    end
    r.value = math.min(21474836, r.value + pile.amount * worth // 10000)
end

return table.freeze({find = find, weigh = weigh})
