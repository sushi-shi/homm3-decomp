--!strict
--@script 22
--@option 56
-- 22 wog, option 56: Earth Messengers become Metamorphs, which change into other creatures in battle.
local api = require("./api")
local wog = require("./wog")
local say = require("./text_wog_22").say
local metamorph = require("./ids").creature.earthMessenger
local spell = require("./ids").spell
local rows = require("./rank_rows")
local last = 196

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.id ~= metamorph then return end
    if e.kind == "singular" then r.text = say("wog.56.name.0")
    elseif e.kind == "plural" then r.text = say("wog.56.name.1")
    elseif e.kind == "creature" then
        local space = if r.text ~= "" and not string.match(r.text, "%s$") then " " else ""
        r.text ..= space .. say("wog.56.name.2")
    end
end

local function notice(e: api.Metamorph, r: api.MetamorphResult)
    r.notice = say("wog.56.transform.2", {
        nameBefore = say(if e.count == 1 then "wog.56.transform.0" else "wog.56.transform.1"),
        nameAfter = api.name(if r.count == 1 then "unit" else "units", r.unit),
    })
end

-- Divide a stack's health without rounding its product in a double.
-- At each step the integer numerator is under 2^49. Only a result that
-- fits a positive native troop count can be placed on the battlefield.
local function units(hp: number, count: number, cost: number, extra: number): number
    local high = (hp // 65536) * count
    local low = (hp % 65536) * count + extra
    return (high // cost) * 65536 + ((high % cost) * 65536 + low) // cost
end

local function quantity(e: api.Metamorph, id: number): number
    if not wog.valid(id) or id == metamorph or id == e.unit or not e.room[id]
        or e.high[id] <= 0 or e.hp[id] <= 0 or e.hp[e.unit] <= 0 then return 0 end
    local count = units(e.hp[e.unit], e.count, e.hp[id], 0)
    return if count <= 2147483647 then count else 0
end

-- Lines 75 to 131, before the first turn.
local function first(e: api.Metamorph, r: api.MetamorphResult)
    -- Drawn, but used for nothing.
    api.draw(0, last)
    local function fits(id: number): boolean
        return e.level[id] >= 1 and e.level[id] <= 5 and e.fight[id] > 0 and quantity(e, id) > 0
    end
    -- The original would draw forever when no creature fits.
    local any = false
    for id = 0,last do any = any or fits(id) end
    if not any then return end
    repeat r.unit = api.draw(0, last) until fits(r.unit)
    r.count = quantity(e, r.unit)
    notice(e, r)
end

-- Lines 151 to 225, after its attack killed a stack.
local function again(e: api.Metamorph, r: api.MetamorphResult)
    local count = quantity(e, e.victim)
    if count <= 0 then return end
    r.unit, r.count = e.victim, count
    notice(e, r)
end

-- Lines 296 to 320, after the battle.
local function restore(e: api.Metamorph, r: api.MetamorphResult)
    if e.count < 1 or e.hp[metamorph] <= 0 then return end
    -- The running loss includes only fallen troops. Changing shape
    -- can discard a fractional creature even in a lossless battle.
    local casualties = math.max(0, e.current - e.count)
    local hp = e.hp[metamorph]
    local losses = e.lost + units(e.hp[e.unit], casualties, hp, e.wound + hp - 1)
    r.unit, r.count = metamorph, math.max(1, e.initial - losses)
end

local function change(e: api.Metamorph, r: api.MetamorphResult)
    if e.count == 0 or e.unit < 0 then return end
    if e.phase == "turn" then
        if e.unit == metamorph then first(e, r) end
    elseif e.origin == metamorph then
        if e.phase == "kill" then again(e, r) else restore(e, r) end
    end
end

-- Lines 38 to 41: in place of quicksand and the Earth Elementals.
local function traits(e: api.CreatureRanks, r: api.CreatureRanksResult)
    if e.unit ~= metamorph then return end
    local resistance = rows.find(r, "a", spell.quicksand)
    if resistance then
        rows.set(resistance, "W", string.byte("+"), 0)
        for rank = 1,10 do resistance.level[rank] = rank * 5 end
    end
    local healing = rows.find(r, "p", spell.earthElemental)
    if healing then
        rows.set(healing, "r", 75, 0)
        for rank = 1,10 do healing.level[rank] = 30 + rank * 5 end
    end
end

return {onMetamorph=api.at(0, change), onDescription=describe, onCreatureRanks=api.at(1100, traits)}
