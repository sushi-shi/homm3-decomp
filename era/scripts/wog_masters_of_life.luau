--!strict
-- WoG 19. Peasants and the hero's own first tier train every morning.
local api = require("./api")
local ids = require("./ids")

local function train(e: api.MorningArmy, r: api.MorningArmyResult)
    if e.day <= 1 or e.town == ids.town.necropolis or e.upgrade < 0
        or (e.neutralTown and e.town == ids.town.conflux) then return end
    for i = 0, 6 do
        if e.units[i] == e.basic or e.units[i] == ids.creature.peasant then
            r.units[i] = e.upgrade
        end
    end
end

return {onMorningArmy=train}
