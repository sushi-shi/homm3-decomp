--!strict
-- ERA Scripts 755
local api = require("./api")
local id = require("./ids").resource

local function reserves(e: api.MineReserve, r: api.MineReserveResult)
    r.minimum = (e.width // 36 + (if e.underground then 1 else 0)) * 10
    r.maximum = r.minimum * 2
end

local function mine(e: api.MineInfo, r: api.MineInfoResult)
    if e.remaining < 0 then
        r.details = "\n\n{Exhausted}"
        return
    end
    local rate = if e.resource == id.gold then 1000
        elseif e.resource == id.wood or e.resource == id.ore then 2 else 1
    r.details = "\n\nRemaining reserves " .. tostring(rate * e.remaining)
end

return { onMineReserve = reserves, onMineInfo = mine }
