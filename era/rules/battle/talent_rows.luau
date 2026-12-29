--!strict
local E = require("../api/events")
local G = require("../api/game")

-- The table stores single-precision intermediate values, including the
-- half point added by a percentage operator. Truncate only at the use site.
local function single(value: number): number
    return G.fromBits(G.toBits(value))
end

local function whole(value: number): number
    local result = math.modf(value)
    return math.clamp(result, -2147483648, 2147483647)
end

local function modify(value: number, row: E.ActiveTalent): number
    local sign = string.char(row.detail)
    if sign == "+" then return single(value + row.level) end
    if sign == "-" then return single(value - row.level) end
    if sign == "%" then return single(value + value * row.level / 100 + 0.5) end
    if sign == "=" then return row.level end
    return value
end

local function rate(stack: E.StackPowers, kind: string, value: number): number
    local code = string.byte(kind)
    value = single(value)
    for i = 0, #stack.rows - 1 do
        local row = stack.rows[i]
        if row.kind == code then value = modify(value, row) end
    end
    return value
end

local function flag(stack: E.StackPowers, name: string): number
    local detail = string.byte(name)
    for i = #stack.rows - 1, 0, -1 do
        local row = stack.rows[i]
        if row.kind == string.byte("f") and row.detail == detail then return row.level end
    end
    return 0
end

return table.freeze({single = single, whole = whole, modify = modify, rate = rate, flag = flag})
