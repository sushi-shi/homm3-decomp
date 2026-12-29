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

-- Build the eligible pool once. An empty set can occur with a restricted
-- roster, so the caller can keep the current creature in that case.
local function unit(draw: number, accepts: (number) -> boolean): number
    local pool: {number} = {}
    for id = 0,196 do
        if valid(id) and accepts(id) then table.insert(pool, id) end
    end
    return if #pool == 0 then -1 else pool[1 + draw % #pool]
end

local function replaceable(count: number, custom: boolean, fixed: boolean, disposition: number): boolean
    return count > 0 and not custom and not (count == 1 and fixed)
        and disposition > 0 and disposition ~= 10
end

local function range(x: number, y: number, z: number, targetX: number, targetY: number, targetZ: number): number?
    return if z == targetZ then (x-targetX)^2 + (y-targetY)^2 else nil
end

return table.freeze({seed=seed, valid=valid, unit=unit, replaceable=replaceable, range=range})
