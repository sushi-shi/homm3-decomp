--!strict
--@library
-- ERA 2.306 FastRand. One closure owns one xoshiro128** stream. This lets
-- the caller roll a whole offer without affecting combat or the next visit.
local split = require("./framework").split
type Roll = (number, number) -> number

local function new(seed: number): Roll
    local s1, a = split(seed)
    local s2, b = split(s1)
    local s3, c = split(s2)
    local _, d = split(s3)

    local function step(): number
        local word = (bit32.lrotate(b * 5, 7) * 9) % 4294967296
        local shifted = bit32.lshift(b, 9)
        c = bit32.bxor(c, a)
        d = bit32.bxor(d, b)
        b = bit32.bxor(b, c)
        a = bit32.bxor(a, d)
        c = bit32.bxor(c, shifted)
        d = bit32.lrotate(d, 11)
        return word
    end

    return function(low: number, high: number): number
        if high <= low then return low end
        local size = high - low + 1
        local word = step()
        if size == 4294967296 then
            return if word < 2147483648 then word else word - size
        end
        -- Skip an incomplete bucket at the end of the range. As in the
        -- engine, use the 100th word even if it is in that bucket.
        local limit = (4294967296 // size) * size
        for _ = 2, 100 do
            if word < limit then break end
            word = step()
        end
        return low + word % size
    end
end

return table.freeze({new=new})
