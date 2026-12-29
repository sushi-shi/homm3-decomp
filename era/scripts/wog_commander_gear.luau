--!strict
--@script 7
--@option 219
-- 7 wog - enhanced artifacts, option 219. Heroes can wear the ten pieces of commander equipment.
-- Each gives a random number of points and one rank of a random secondary skill, no skill twice.
local api = require("./api")
local shuffle = require("./wog").shuffle
local say = require("./text_wog_7").say
local slots = {4,6,4,1,3,8,5,7,5,7}
local primary = {1,2,1,2,4,8,1,12,2,15}

local function assign(e: api.GearRoll, r: api.GearRollResult)
    local choices: {number} = {}
    for skill=0,27 do
        if e.available[skill] and not (e.warfare and (skill==10 or skill==20 or skill==27)) then
            table.insert(choices,skill)
        end
    end
    shuffle(choices)
    for i=0,9 do
        if #choices == 0 then break end
        r.slots[i], r.mask[i] = slots[i+1],primary[i+1]
        r.values[i] = api.draw(1,5)
        r.lessons[i] = table.remove(choices) :: number
    end
end

local function describe(e: api.GearText, r: api.GearTextResult)
    r.text = "{" .. api.name("artifact",e.item) .. "}" .. say("wog.endl") .. say("wog.endl") ..
        say("wog.219." .. tostring(e.item) .. ".description",{value=e.value,skillName=e.skill})
end

-- A captured piece worn by the winner grants its rank. Only a temporary
-- transfer during a fight is suppressed. A hero keeps Expert permanently.
local function equipment(e: api.Equipment, r: api.EquipmentResult)
    local skill=e.assigned
    if skill<0 or e.temporary then return end
    local rank=e.skills[skill]
    if rank>=3 then return end
    if e.phase=="equip" then
        r.rank=if rank==2 then "teach" else "lend"
    elseif e.phase=="remove" and rank>0 and (e.loan==skill or e.loan==-2) then
        r.rank="release"
    else
        return
    end
    r.skill=skill
end

return {onGearRoll=assign,onGearText=describe,onEquipment=equipment}
