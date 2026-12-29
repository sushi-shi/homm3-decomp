--!strict
--@library
-- Advanced Classes 37714 and 38255. Both helpers try up to 41 neighboring
-- positions. A direction off the board abandons this attempt immediately.
local api = require("./api")
local units = require("./ids").creature

local function place(board: api.BattleFormation, arrival: api.BattleArrival, unit: number, strength: number): boolean
    if not board.room then return false end
    local machine = unit >= units.ballista and unit <= units.ammoCart
    local wide = (unit >= units.blackKnight and unit <= units.ghostDragon) or unit == units.ballista or unit == units.firstAidTent
    for _ = 1, 41 do
        local spot = board.spaces[api.draw(0, 5)]
        if spot.hex < 0 or spot.hex > 189 then return false end
        if not spot.open or (wide and not spot.wide) then continue end
        arrival.unit, arrival.count, arrival.hex = unit, 1, spot.hex
        local scale = math.clamp(strength, 0, 107374182)
        arrival.health = scale * 10
        arrival.attack = scale * (if machine then 10 else 5)
        arrival.defense = arrival.attack
        if not machine then
            arrival.damage, arrival.bonus = scale * 20, 20
        end
        return true
    end
    return false
end

return table.freeze({place = place})
