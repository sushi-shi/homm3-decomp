--!strict
local G = require("../api/game")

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

return table.freeze({
    maximum = maximum,
    bounded = bounded,
    succeeds = succeeds,
    divideProduct = divideProduct,
})
