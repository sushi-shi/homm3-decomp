--!strict
-- Field study adds Learning Stone XP per level above one, before Learning.
--@setting 50
--@range 0 1000
--@option -
local api = require("./api")
local stone = require("./ids").object.learningStone

local function award(event: api.AdventureQuery, result: api.AdventureQueryResult, setting: number)
    local visit = event.offer.visit
    if event.purpose ~= "experience" or visit.object ~= stone or event.offer.used then return end
    local bonus = setting * math.max(0, visit.level - 1)
    result.value = math.min(10000000, result.value + bonus)
end

return { onAdventureQuery = api.at(20, award) }
