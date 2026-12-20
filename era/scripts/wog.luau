--!strict
--@library
-- WoG script helpers shared across object, economy and battle modules.
local function valid(id: number): boolean
    return id >= 0 and id <= 196 and id ~= 122 and id ~= 124 and id ~= 126 and id ~= 128
        and (id < 145 or id > 149) and (id < 160 or id > 163) and (id < 174 or id > 191)
end

local function axis(n: number): number
    return if n < 1 or n > 255 then 255 else n
end

local function seed(value: number, x: number, y: number, z: number): number
    return (value*255*axis(x)*255*axis(y) + (if z < 1 then value else z))%4294967296
end

return table.freeze({seed=seed, valid=valid})
