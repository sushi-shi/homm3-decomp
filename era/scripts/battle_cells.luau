--!strict
--@library
local api = require("./api")

-- Slots point at the rear cell. The other half faces the opposing edge.
type Occupied = {[number]: boolean}
local function open(e: api.BattleDeploy, taken: Occupied, hex: number): boolean
    return hex > 0 and hex < 186 and hex % 17 ~= 0 and hex % 17 ~= 16
        and not e.blocked[hex] and not taken[hex]
end

local function fits(e: api.BattleDeploy, taken: Occupied, hex: number, step: number): boolean
    return open(e, taken, hex) and (step == 0 or open(e, taken, hex + step))
end

-- Prefer the lower index on equal distances. Rows alternate by half a cell.
local function nearest(e: api.BattleDeploy, taken: Occupied, at: number, step: number): number
    if fits(e, taken, at, step) then return at end
    local x, y = at % 17, at // 17
    local chosen, distance = 0, math.huge
    for hex = 1, 185 do
        if fits(e, taken, hex, step) then
            local row = hex // 17
            local dx, dy = 2 * (hex % 17 - x) + y % 2 - row % 2, row - y
            local d = dx * dx + 3 * dy * dy
            if d < distance then chosen, distance = hex, d end
        end
    end
    return chosen
end

return { fits = fits, nearest = nearest }
