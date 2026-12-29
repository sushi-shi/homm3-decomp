--!strict
-- ERA Scripts 775
local api = require("./api")
local c = require("./ids").creature
local text = require("./english").es775
local format = require("./messages").format
type Offer = {into: number, sources: {{number}}, story: string}
local offers: {[number]: Offer} = {
    [73] = {into=c.halfling, sources={{c.peasant, 15, 25}}, story=text.dwell73},
    [78] = {into=c.rogue, sources={{c.peasant, 5, 25}, {c.halfling, 5, 15}}, story=text.dwell78},
    [77] = {into=c.nomad, sources={{c.rogue, 4, 8}, {c.boar, 6, 8}}, story=text.dwell77},
    [79] = {into=c.troll, sources={{c.boar, 3, 8}, {c.nomad, 3, 7}}, story=text.dwell79},
    [76] = {into=c.mummy, sources={{c.peasant, 3, 25}, {c.halfling, 3, 15}, {c.rogue, 4, 8}}, story=text.dwell76},
    [98] = {into=c.werewolf, sources={{c.peasant, 3, 25}, {c.halfling, 3, 15}, {c.rogue, 4, 8}}, story=text.dwell98},
}

local function exchange(e: api.DwellingExchange, r: api.DwellingExchangeResult)
    local offer = offers[e.subtype]
    if not offer then return end
    local total = 0
    for _, source in offer.sources do
        local count, slot = 0, -1
        for i = 0, 6 do
            if e.creatures[i] == source[1] then
                count += e.counts[i]
                slot, r.remove[i] = i, true
            end
        end
        if slot ~= -1 and r.slot == -1 then r.slot = slot end
        total += count * source[2] / source[3]
    end
    if total < 1 then return end
    r.count = math.floor(total)
    r.creature = offer.into
    r.prompt = format(offer.story, {hero=e.hero, num=r.count})
end

return { onDwellingExchange = exchange }
