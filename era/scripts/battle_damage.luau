--!strict
--@library
local api = require("./api")

-- HE:A2 uses physical slots. Each equipped item contributes once even
-- when a hero wears two copies or a combination containing that item.
local function equipment(h: api.DamageHero, bonuses: {[number]: number}): number
    local total = 0
    for item, amount in bonuses do
        for slot = 0, 18 do
            if h.worn[slot] == item then
                total += amount
                break
            end
        end
    end
    return total
end

local function worn(h: api.DamageHero): {[number]: boolean}
    local present: {[number]: boolean} = {}
    for slot = 0, 18 do
        local id = h.worn[slot]
        if id >= 0 then present[id] = true end
    end
    return present
end

return {equipment=equipment, worn=worn}
