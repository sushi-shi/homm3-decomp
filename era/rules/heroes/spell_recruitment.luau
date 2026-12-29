--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Spells = require("./hero_spells")

local function allow(e: E.SpellDefinition, r: E.SpellDefinitionResult)
    if not e.source and Spells.elemental(e.id) then r.adventure = true end
end

local function price(e: E.AdventureMagic, index: number): number
    return G.measure("cost", e.prices[index])
end

local function legal(e: E.AdventureMagic, index: number): boolean
    return e.learned[index] and e.fits[index] and e.units[index] >= 0
        and e.counts[index] > 0 and price(e, index) <= e.mana
end

-- Terrain can qualify a spell. Prefer the highest learned school,
-- breaking ties in Earth, Fire, Water, Air order.
local function bestSchool(e: E.AdventureMagic): number
    local best = -1
    for _, index in ipairs({1, 0, 2, 3}) do
        if e.levels[index] == 3 and legal(e, index) and (best < 0 or e.skills[index] > e.skills[best]) then
            best = index
        end
    end
    return best
end

local function summon(e: E.AdventureMagic, r: E.AdventureMagicResult)
    if e.purpose == "movement" then return end
    local automatic = e.purpose == "automatic"
    if not automatic and not Spells.elemental(e.spell) then return end
    local index = e.spell - Spells.id.summonFire
    if not automatic then r.cost = price(e, index) end
    if e.purpose == "book" then return end

    r.action = "stop"
    local text = T.summon_elementals
    if e.cursed or e.used then
        if not automatic then r.notice = if e.cursed then text.cursed() else text.used() end
        return
    end
    if automatic then
        index = bestSchool(e)
        if index < 0 then return end
        r.cost = price(e, index)
    elseif not legal(e, index) then
        if not e.fits[index] then
            r.notice = text.noRoom()
        elseif e.mana < r.cost then
            r.notice = text.noMana()
        end
        return
    end
    r.unit = e.units[index]
    r.count = e.counts[index]
    r.action = "recruit"
    r.weekly = true
    if e.human then r.sound = "SUMNELM.wav" end
end

return table.freeze({allow = allow, summon = summon})
