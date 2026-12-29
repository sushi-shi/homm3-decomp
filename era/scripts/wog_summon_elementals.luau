--!strict
--@script 4
--@option 74
-- WoG 74. A hero may summon elementals into the army once a week, for ten times the
-- price of the spell in combat.
local api = require("./api")
local say = require("./text_wog_4").say
local ids = require("./ids")
-- Lines 15 to 17. Keep the four combat spells in the adventure book too.
local function spell(e: api.SpellDefinition, r: api.SpellDefinitionResult)
    if e.id >= ids.spell.fireElemental and e.id <= ids.spell.airElemental then
        r.adventure = true
    end
end

local function price(e: api.AdventureMagic, index: number): number
    return math.min(e.prices[index] * 10, 1000000)
end

-- Lines 136 to 225. Terrain can qualify a spell, but prefer the highest
-- learned rank, breaking ties in Earth, Fire, Water, Air order.
local function computer(e: api.AdventureMagic): number
    local best, level = -1, -1
    for _, i in {1, 0, 2, 3} do
        if e.learned[i] and e.levels[i] == 3 and e.fits[i] and e.skills[i] > level
            and price(e, i) <= e.mana then
            best, level = i, e.skills[i]
        end
    end
    return best
end

local function summon(e: api.AdventureMagic, r: api.AdventureMagicResult)
    local index = e.spell - ids.spell.fireElemental
    if e.purpose == "movement" then return end
    if e.purpose ~= "automatic" then
        if index < 0 or index > 3 then return end
        r.cost = price(e, index)
        if e.purpose == "book" then return end
    end
    r.action = "stop"
    if e.cursed then return end
    if e.used then
        if e.spell ~= -1 then r.notice = say("wog.74.msg") end
        return
    end
    if e.purpose == "automatic" then
        index = computer(e)
        if index < 0 then return end
        r.cost = price(e, index)
    end
    if index < 0 or index > 3 or e.mana < r.cost then return end
    r.action, r.weekly = "recruit", true
    r.unit = e.units[index]
    r.count = if e.counts[index] > 0 then e.counts[index]
        else math.max(0, e.power) * math.clamp(e.levels[index] + 1, 2, 4)
end
return {onSpellDefinition=spell, onAdventureMagic=api.at(74, summon)}
