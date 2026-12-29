--!strict
--@option 755
-- ERA Scripts 755
local api = require("./api")
local id = require("./ids").resource

local function reserves(e: api.MineReserve, r: api.MineReserveResult)
    r.minimum = (e.width // 36 + (if e.underground then 1 else 0)) * 10
    r.maximum = r.minimum * 2
end

local function mine(e: api.MineInfo, r: api.MineInfoResult)
    local rate = if e.resource == id.gold then 1000
        elseif e.resource == id.wood or e.resource == id.ore then 2 else 1
    r.amount = rate * e.remaining
end

return { onMineReserve = reserves, onMineInfo = mine }
