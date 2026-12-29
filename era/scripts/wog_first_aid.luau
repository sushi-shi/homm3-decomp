--!strict
-- WoG 204. Heal the first surviving stack with affordable casualties.
local api = require("./api")

local function rescue(e: api.FieldRescue,r: api.FieldRescueResult)
    local health=(e.roll+e.level)*(1+e.rank+(if e.ammo then 1 else 0))
    for j=0,6 do
        local i=(j+e.first)%7
        if e.losses[i]>0 and e.health[i]>0 and health>=e.health[i] then
            r.slot=i
            r.count=math.min(health//e.health[i],e.losses[i])
            return
        end
    end
end

return {onFieldRescue=rescue}
