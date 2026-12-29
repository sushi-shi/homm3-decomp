--!strict
local G = require("./game")

local maximum = 2147483647

local function bounded(n: number): number
    return math.clamp(n, 0, maximum)
end

-- Whole percentages keep the game's original die. Fractional chances
-- still spend just one draw.
local function succeeds(chance: number): boolean
    if chance % 100 == 0 then
        return G.roll(1, 100) <= chance // 100
    end
    return G.roll(1, 10000) <= chance
end

-- A stack's total value can exceed the exact integer range of a number.
-- Split one factor into two halves before dividing. Only the quotient
-- can overflow that range, by which point the result is already capped.
local function divideProduct(count: number, value: number, divisor: number, adjustment: number): (number, number)
    local upper = (count // 65536) * value
    local lower = (upper % divisor) * 65536 + (count % 65536) * value + adjustment
    return (upper // divisor) * 65536 + lower // divisor, lower % divisor
end

-- The original tables keep single-precision intermediates. Round to 24
-- significant bits, ties to even. Zero, infinities and NaN pass through.
local function single(value: number): number
    if value == 0 or value ~= value or math.abs(value) == math.huge then return value end
    local fraction, exponent = math.frexp(math.abs(value))
    local scaled = fraction * 16777216
    local whole = math.floor(scaled)
    if scaled - whole > 0.5 or (scaled - whole == 0.5 and whole % 2 == 1) then whole += 1 end
    local rounded = math.ldexp(whole, exponent - 24)
    return if value < 0 then -rounded else rounded
end

local function percentage(points: number): string
    local text = tostring(points // 100)
    if points % 100 ~= 0 then
        text ..= "." .. tostring(points // 10 % 10)
        if points % 10 ~= 0 then text ..= tostring(points % 10) end
    end
    return text .. "%"
end

return table.freeze({
    maximum = maximum,
    bounded = bounded,
    succeeds = succeeds,
    percentage = percentage,
    single = single,
    divideProduct = divideProduct,
})
