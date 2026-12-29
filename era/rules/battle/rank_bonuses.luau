--!strict
local G = require("../api/game")
local E = require("../api/events")
local C = require("../api/catalog")
local Training = require("./troop_training")

local function clear(row: E.RankRow)
    row.kind = 0
    row.detail = 0
    for rank = 0, #row.level - 1 do row.level[rank] = 0 end
end

local function copy(from: E.RankRow, to: E.RankRow)
    to.kind = from.kind
    to.detail = from.detail
    for rank = 0, #from.level - 1 do to.level[rank] = from.level[rank] end
end

-- The imported sheet uses a byte for each kind and operator. Keep only
-- stats for basic progression. Class summons are handled by their own
-- combat rules, so the sheet must never cast the same summons again.
local function abilities(e: E.CreatureRanks, r: E.CreatureRanksResult)
    if not Training.handles() then return end
    local kept = 0
    for i = 0, #r.rows - 1 do
        local row = r.rows[i]
        if row.kind == 0 then continue end
        local kind = string.char(row.kind)
        if e.basic then
            if string.find("ADHmMS", kind, 1, true) then
                if kept ~= i then copy(row, r.rows[kept]) end
                kept += 1
            end
        elseif G.enabled("advanced_classes") and row.detail >= 66 and row.detail <= 69 and string.find("Jacjps", kind, 1, true) then
            clear(row)
        end
    end
    if e.basic then
        for i = kept, #r.rows - 1 do clear(r.rows[i]) end
    end

    -- These enhanced monster traits apply at every rank.
    if e.penetration == 0 and not e.slowImmune then return end
    for i = 0, #r.rows - 1 do
        local row = r.rows[i]
        if row.kind ~= 0 then continue end
        row.kind = if e.penetration > 0 then string.byte("b") else string.byte("w")
        row.detail = if e.penetration > 0 then string.byte("=") else string.byte("S")
        for rank = 0, #row.level - 1 do
            row.level[rank] = if e.penetration > 0 then e.penetration else 1
        end
        break
    end
end

local function increase(base: number, op: string, amount: number, flat: number): number
    local multiplier = if flat ~= 0 then 2 else 1
    local gain = 0
    if op == "+" then
        gain = amount * multiplier
    elseif op == "-" then
        gain = -amount * multiplier
    elseif op == "%" then
        local scaled = math.modf((base * (100 + amount * multiplier) + 50) / 100)
        gain = scaled - base
    elseif op == "=" then
        -- An absolute target already includes the creature's original stat.
        gain = (amount - base) * multiplier
    end
    return math.clamp(gain + flat, -2147483648, 2147483647)
end

-- Attack, defense, maximum and minimum damage at rank ten.
local maxima = table.freeze({
    {3, 3, 2, 2}, {4, 4, 4, 3}, {5, 5, 5, 5}, {8, 8, 5, 4},
    {8, 8, 7, 7}, {9, 9, 9, 8}, {10, 10, 10, 10},
})

local function ordinary(e: E.StackBonuses, out: E.StackStats)
    local gains = maxima[Training.tierOf(e.level)]
    out.hp = increase(e.base.hp, "%", e.rank * 5, out.hp)
    out.attack = increase(0, "+", e.rank * gains[1] // 10, out.attack)
    out.defense = increase(0, "+", e.rank * gains[2] // 10, out.defense)
    out.high = increase(0, "+", e.rank * gains[3] // 10, out.high)
    out.low = increase(0, "+", e.rank * gains[4] // 10, out.low)
end

-- Report the whole bonus from the original stats. The battle applies only
-- its change, preserving spent shots, casts and retaliations.
local function bonuses(e: E.StackBonuses, r: E.StackBonusesResult)
    if not Training.handles() then return end
    local c = C.creature
    if e.plain and (e.unit == c.arrowTowers or
        (e.original < 0 and e.unit >= c.paladinA and e.unit <= c.astralSpiritD)) then return end
    local hp = if e.banner == 0 then 2 else 0
    local attack = if e.banner == 1 then 2 else 0
    local defense = if e.banner == 2 then 2 else 0
    local damage = if e.banner == 3 then 1 else 0
    local speed = if e.banner == 4 then 1 else 0

    -- A banner retains its flat bonus even when the sheet has no matching row.
    local out = r.gain
    out.hp = hp
    out.attack = attack
    out.defense = defense
    out.low = damage
    out.high = damage
    out.speed = speed
    out.shots = 0
    out.spells = 0
    out.responses = 0
    if not e.sheet then
        ordinary(e, out)
    else
        local base = e.base
        for i = 0, #e.rows - 1 do
            local row = e.rows[i]
            if row.kind == 0 then continue end
            local kind, op = string.char(row.kind), string.char(row.detail)
            local n = row.level[e.rank]
            if e.meleeOnly and (kind == "O" or (kind == "f" and (op == "S" or op == "E"))) then continue end
            if kind == "H" then
                out.hp = increase(base.hp, op, n, hp)
            elseif kind == "A" then
                out.attack = increase(base.attack, op, n, attack)
            elseif kind == "D" then
                out.defense = increase(base.defense, op, n, defense)
            elseif kind == "m" then
                out.low = increase(base.low, op, n, damage)
            elseif kind == "M" then
                out.high = increase(base.high, op, n, damage)
            elseif kind == "S" then
                out.speed = increase(base.speed, op, n, speed)
            elseif kind == "O" then
                out.shots = increase(base.shots, op, n, 0)
            elseif kind == "P" then
                out.spells = increase(base.spells, op, n, 0)
            elseif kind == "R" then
                out.responses = increase(1, op, n, 0)
            elseif kind == "f" then
                if e.previous >= 0 and row.level[e.previous] == n then continue end
                if n == 1 then
                    r.traits[i] = 1
                elseif n ~= 2 and not e.keepAbilities then
                    r.traits[i] = -1
                end
            end
        end
    end
    if e.banner == 8 then out.responses += 2 end
end

return table.freeze({abilities = abilities, bonuses = bonuses})
