--!strict
-- WoG 193. Ballistics, Artillery and First Aid share one level and one skill slot.
local api = require("./api")
local s = require("./ids").skill
local unit = require("./ids").creature
local skills = {s.ballistics, s.artillery, s.firstAid}

local function group(e: api.Warfare, r: api.WarfareResult)
    local level = math.max(e.mastery[0], e.mastery[1], e.mastery[2])
    local icon = if e.current > 0 then e.current else s.artillery
    if e.change == "set" then
        if level == 0 then icon = e.skill end
        level = e.level
    elseif e.change == "cycle" then
        icon = skills[(table.find(skills, icon) or 1) % 3 + 1]
    elseif e.change == "choose" then
        icon = e.skill
    elseif e.change == "offer" and level == 0 then
        icon = skills[e.roll+1]
    elseif e.change == "initialize" then
        icon = s.artillery
    end
    r.level = level
    r.representative = if level > 0 or e.change == "offer" then icon else -1
end

local function tent(e: api.Creature, r: api.CreatureResult)
    if e.id == unit.firstAidTent and r.hitPoints == 75 then r.hitPoints = 750 end
end

return {onWarfare=group, onCreature=tent}
