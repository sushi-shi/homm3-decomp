--!strict
-- WoG option 219. Ten pieces of commander equipment can be worn by heroes.
local api = require("./api")
local slots = {4,6,4,1,3,8,5,7,5,7}
local primary = {1,2,1,2,4,8,1,12,2,15}

local function assign(e: api.GearRoll, r: api.GearRollResult)
    local choices: {number} = {}
    for skill=0,27 do
        if e.available[skill] and not (e.warfare and (skill==10 or skill==20 or skill==27)) then
            table.insert(choices,skill)
        end
    end
    for i=0,9 do
        if #choices == 0 then break end
        local k = e.draw[2*i]%#choices+1
        r.slots[i], r.mask[i] = slots[i+1],primary[i+1]
        r.values[i],r.lessons[i] = 1+e.draw[2*i+1]%5, choices[k]
        table.remove(choices,k)
    end
end

local function change(e: api.GearChange, r: api.GearChangeResult)
    if e.mastery == 3 then return end
    if e.equip then
        if e.mastery>0 or not e.full then r.mastery=e.mastery+1 end
    elseif e.mastery>0 then
        r.mastery=e.mastery-1
    end
end

return {onGearRoll=assign,onGearChange=change}
