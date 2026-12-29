--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Orders = require("./creature_orders")
local N = require("./battle_numbers")
local original = C.creature.earthMessenger

local function bodies(e: E.Metamorph, unit: number): number
    if not Orders.soldier(unit) or unit == e.unit or unit == original or not e.room[unit]
        or e.high[unit] < 1 or e.hp[unit] < 1 then return 0 end
    local count = N.divideProduct(e.count, e.hp[e.unit], e.hp[unit], -e.wound)
    if count > N.maximum or count < 1 then return 0 end
    return count
end

local function reshape(e: E.Metamorph, r: E.MetamorphResult)
    if e.origin ~= original or e.count < 1 or not Orders.soldier(e.unit)
        or e.hp[e.unit] < 1 or e.hp[original] < 1 then return end
    if e.phase == "end" then
        -- Assuming a form rounds down for free. Round combined losses only
        -- once, when converting the casualties back to Metamorphs.
        local fallen = math.max(0, e.current - e.count)
        local hp = e.hp[original]
        local losses = N.divideProduct(fallen, e.hp[e.unit], hp, e.wound + hp - 1)
        r.unit = original
        r.count = math.max(1, e.initial - e.lost - losses)
        return
    end

    local unit = e.victim
    if e.phase == "turn" then
        if e.unit ~= original then return end
        local available: {number} = {}
        local limit = G.measure("limit", 7, {high = 7})
        for id = 0, #e.level - 1 do
            if e.level[id] >= 1 and e.level[id] < limit and e.fight[id] > 0 and bodies(e, id) > 0 then
                table.insert(available, id)
            end
        end
        if #available == 0 then return end
        unit = available[1 + G.roll(0, #available - 1)]
    end
    local count = bodies(e, unit)
    if count == 0 then return end
    r.unit = unit
    r.count = count
    local form = if count == 1 then G.name("unit", unit) else G.name("units", unit)
    r.notice = if e.count == 1 then T.metamorphs.singleChange({form = form})
        else T.metamorphs.groupChange({form = form})
end

local function describe(e: E.Description, r: E.DescriptionResult)
    if e.id ~= original then return end
    if e.kind == "singular" then
        r.text = T.metamorphs.singular()
    elseif e.kind == "plural" then
        r.text = T.metamorphs.plural()
    elseif e.kind == "creature" then
        r.text = T.metamorphs.hint()
    end
end

local function replace(r: E.CreatureRanksResult, oldKind: number, oldDetail: number,
                       kind: number, detail: number, base: number)
    local slot = -1
    for i = 0, #r.rows - 1 do
        local row = r.rows[i]
        if row.kind == oldKind and row.detail == oldDetail then
            slot = i
            break
        end
        if row.kind == 0 and slot < 0 then slot = i end
    end
    if slot < 0 then return end
    local row = r.rows[slot]
    row.kind = kind
    row.detail = detail
    row.level[0] = 0
    for rank = 1, #row.level - 1 do
        row.level[rank] = G.measure("power", base, {rank = rank, high = 255})
    end
end

local function abilities(e: E.CreatureRanks, r: E.CreatureRanksResult)
    if e.unit ~= original or e.basic then return end
    replace(r, string.byte("a"), 10, string.byte("W"), string.byte("+"), 0)
    replace(r, string.byte("p"), 67, string.byte("r"), 75, 30)
end

return table.freeze({reshape = reshape, describe = describe, abilities = abilities})
