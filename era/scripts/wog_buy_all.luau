--!strict
-- WoG 180. Allocate all affordable recruits, highest tier first.
local api = require("./api")

local function buy(e: api.BulkOrder, r: api.BulkOrderResult)
    local left: {[number]: number} = {}
    for i = 0,7 do left[i] = e.funds[i] end
    local present: {[number]: number} = {}
    for i = 0, 6 do
        local t = e.troops[i]
        if t.unit >= 0 and t.count > 0 then present[t.unit] = (present[t.unit] or 0) + t.count end
    end
    local free = 7
    for _ in present do free -= 1 end
    local hasCreatures, space, bought = false, false, false
    for tier = 6, 0, -1 do
        local line = e.lines[tier]
        if line.unit < 0 or line.stock == 0 then continue end
        hasCreatures = true
        if free == 0 and present[line.unit] == nil then continue end
        space = true
        local count = math.min(line.stock, 2147483647-(present[line.unit] or 0))
        for i = 0, 7 do
            if line.cost[i] > 0 then count = math.min(count,math.floor(left[i]/line.cost[i])) end
        end
        if count <= 0 then continue end
        if present[line.unit] == nil then free -= 1 end
        present[line.unit] = (present[line.unit] or 0)+count
        r.purchase[tier] = count
        bought = true
        for i = 0, 7 do left[i] -= count*line.cost[i] end
    end
    if not bought then
        r.notice = if not hasCreatures then "No troops are available today."
            elseif not space then "There is no room in this garrison."
            else "You cannot afford any troops."
    end
end

return { onBulkOrder = buy }
