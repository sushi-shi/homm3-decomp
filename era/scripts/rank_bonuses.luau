--!strict
--@library
-- WoG CrExpBon::Apply. A banner doubles the selected gain and adds a
-- flat amount. Spent shots, spells and responses belong to the battle.
local api = require("./api")

local function gain(base: number, sign: string, value: number, boost: number): number
    local amount = if boost > 0 then value * 2 else value
    local result = base
    if sign == "+" then result += amount
    elseif sign == "-" then result -= amount
    elseif sign == "%" then result += base * amount / 100 + 0.5
    elseif sign == "=" then result = amount end
    result += boost
    return (if result < 0 then math.ceil(result) else math.floor(result)) - base
end

-- Without the expanded table each tier has its own maximum gains.
local maxima = {
    {3,3,2,2}, {4,4,4,3}, {5,5,5,5}, {8,8,5,4},
    {8,8,7,7}, {9,9,9,8}, {10,10,10,10},
}

local function ordinary(e: api.StackBonuses, b: api.MutableStackStats)
    local maximum, rank, banner = maxima[e.tier], e.rank, e.banner
    b.hp = gain(e.base.hp, "%", 5 * rank, if banner == 0 then 2 else 0)
    b.attack = rank * maximum[1] // 10
    b.defense = rank * maximum[2] // 10
    b.high = rank * maximum[3] // 10
    b.low = rank * maximum[4] // 10
    if banner == 1 then b.attack = 2 * b.attack + 2
    elseif banner == 2 then b.defense = 2 * b.defense + 2
    elseif banner == 3 then b.low, b.high = 2 * b.low + 1, 2 * b.high + 1
    elseif banner == 4 then b.speed = 1 end
end

local function bonuses(e: api.StackBonuses, r: api.StackBonusesResult)
    local base, b, banner = e.base, r.gain, e.banner
    if not e.sheet then
        ordinary(e, b)
    else
        for i = 0,13 do
            local row = e.rows[i]
            if row.kind == 0 then continue end
            local kind, detail, amount = string.char(row.kind), string.char(row.detail), row.level[e.rank]
            if e.meleeOnly and (kind == "O" or (kind == "f" and (detail == "S" or detail == "E"))) then
                continue
            end
            if kind == "H" then b.hp = gain(base.hp, detail, amount, if banner == 0 then 2 else 0)
            elseif kind == "A" then b.attack = gain(base.attack, detail, amount, if banner == 1 then 2 else 0)
            elseif kind == "D" then b.defense = gain(base.defense, detail, amount, if banner == 2 then 2 else 0)
            elseif kind == "m" then b.low = gain(base.low, detail, amount, if banner == 3 then 1 else 0)
            elseif kind == "M" then b.high = gain(base.high, detail, amount, if banner == 3 then 1 else 0)
            elseif kind == "S" then b.speed = gain(base.speed, detail, amount, if banner == 4 then 1 else 0)
            elseif kind == "O" then b.shots = gain(base.shots, detail, amount, 0)
            elseif kind == "P" then b.spells = gain(base.spells, detail, amount, 0)
            elseif kind == "R" then b.responses = gain(1, detail, amount, 0)
            elseif kind == "f" and (e.previous < 0 or row.level[e.previous] ~= amount) then
                -- GEM ArchBugFixes leaves a creature's existing abilities intact.
                if amount == 1 then r.traits[i] = 1
                elseif amount ~= 2 and not e.keepAbilities then r.traits[i] = -1 end
            end
        end
    end
    if banner == 8 then b.responses += 2 end
end

return {bonuses=bonuses}
