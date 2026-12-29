--!strict
--@script 30
--@option 206
-- WoG 206. As many stacks as the hero has levels of Luck, each with a chance of its own.
local api = require("./api")

local function deploy(e: api.LuckyRanks, r: api.LuckyRanksResult)
    local pool: {number} = {}
    for i = 0, 6 do
        if e.unit[i] >= 0 then table.insert(pool, i) end
    end
    local size = #pool
    if e.luck < 1 or size == 0 then return end
    -- Shuffles the slots, then takes them from the end.
    for i = 1, size-1 do
        local k = api.draw(i-1, size-1)+1
        pool[i], pool[k] = pool[k], pool[i]
    end
    for _ = 1, math.min(e.luck, size) do
        local slot = table.remove(pool) :: number
        if 10*e.luck >= api.draw(1, 100) then r.fortune[slot] = true end
    end
end

return {onLuckyRanks=deploy}
