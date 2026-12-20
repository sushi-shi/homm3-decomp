--!strict
--@library
-- ERA Scripts shared rules. The game supplies typed objects and the caller's
-- current map, hero and battle state directly through event records.
local unit = require("./ids").creature

local function normalCreature(id: number): boolean
    return id >= 0 and id ~= unit.notUsed1 and id ~= unit.notUsed2
        and id ~= unit.notUsed3 and id ~= unit.notUsed4
        and (id < unit.catapult or id > unit.arrowTowers)
        and (id < unit.emissaryOfWar or id > unit.emissaryOfLore)
        and (id < unit.commanderFirstA or id > unit.commanderLastD)
end

local function enough(stock: {read [number]: number}, cost: {read [number]: number}): boolean
    for res, quantity in cost do
        if quantity > (stock[res] or 0) then return false end
    end
    return true
end

local function landMode(surface: number, water: number): boolean
    return surface > 0 and water * 100 // surface < 15
end

return table.freeze({normalCreature=normalCreature, enough=enough, landMode=landMode})
