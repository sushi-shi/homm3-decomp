--!strict
--@option 775
-- ERA Scripts 775
local api = require("./api")
local ids = require("./ids")
local box = require("./box")
local c = ids.creature
local say = require("./text_es775").say
type Offer = {into: number, sources: {{number}}}
local offers: {[number]: Offer} = {
    [73] = {into=c.halfling, sources={{c.peasant, 15, 25}}},
    [78] = {into=c.rogue, sources={{c.peasant, 5, 25}, {c.halfling, 5, 15}}},
    [77] = {into=c.nomad, sources={{c.rogue, 4, 8}, {c.boar, 6, 8}}},
    [79] = {into=c.troll, sources={{c.boar, 3, 8}, {c.nomad, 3, 7}}},
    [76] = {into=c.mummy, sources={{c.peasant, 3, 25}, {c.halfling, 3, 15}, {c.rogue, 4, 8}}},
    [98] = {into=c.werewolf, sources={{c.peasant, 3, 25}, {c.halfling, 3, 15}, {c.rogue, 4, 8}}},
}

-- FU7912 (lines 42-46) writes each term and the sum to ERM float variables.
local function single(value: number): number
    return string.unpack("<f", string.pack("<f", value)) :: number
end

local function exchange(e: api.AdventureUse, r: api.AdventureUseResult)
    local visit = e.offer.visit
    if visit.object ~= ids.object.creatureGenerator1 then return end
    local offer = offers[visit.subtype]
    if not offer then return end

    local yes, no = r.options[0], r.options[1]
    local total, kinds, target = 0, 0, -1
    for _, source in offer.sources do
        local count, slot = 0, -1
        for i = 0, 6 do
            local stack = visit.army[i]
            if stack.unit == source[1] and stack.count > 0 and stack.banners == 0 then
                count += stack.count
                slot, yes.change.army[i].kind = i, "dismiss"
            end
        end
        -- FU7913 puts the new troops in the last slot of the first matching kind.
        if target == -1 then target = slot end
        local product = single(single(count) * source[2])
        total = single(total + single(product / source[3]))
        if count > 0 then
            local picture = r.pictures[kinds]
            picture.kind, picture.id = 21, box.troops(count, source[1])
            kinds += 1
        end
    end
    if total < 1 or total > 2147483647 then return end

    local count = math.floor(total)
    local incoming = yes.change.army[target]
    incoming.kind, incoming.unit, incoming.count = "convert", offer.into, count
    yes.id, yes.proceed = 1, true
    no.id, no.proceed = 2, true
    r.mode, r.pick = "confirm", yes.id
    local name = api.name(if count == 1 then "unit" else "units", offer.into)
    r.text = say("es.775.dwell" .. visit.subtype, {hero=e.name, num=count, mon=name})
end

return { onAdventureUse = exchange }
