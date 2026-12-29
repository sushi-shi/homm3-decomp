--!strict
local G = require("../api/game")

-- A whole percentage uses the usual percentile roll. A fraction needs
-- the finer scale, but consumes exactly one draw as well.
local function succeeds(chance: number): boolean
    if chance % 100 == 0 then return G.roll(1, 100) <= chance // 100 end
    return G.roll(1, 10000) <= chance
end

local function percentage(points: number): string
    local text = tostring(points // 100)
    if points % 100 ~= 0 then
        text ..= "." .. tostring(points // 10 % 10)
        if points % 10 ~= 0 then text ..= tostring(points % 10) end
    end
    return text .. "%"
end

return table.freeze({succeeds = succeeds, percentage = percentage})
