--!strict
--@setting -1
--@option 878
-- ERA Scripts 878. The default uses the five percentages in option 878.ini.
local api = require("./api")
local skill = require("./ids").skill
local say = require("./text_es878").say

local function release(e: api.AdventureEnd, r: api.AdventureEndResult, setting: number)
    local band = e.encounter
    if not e.visit.human or band.outcome ~= "fled" or band.hp <= 0 then return end
    local percent = if setting < 0 then 100 - 20 * e.progress.difficulty else math.min(setting, 1000)
    local xp = band.count * band.hp * percent // 100
    local bonus = 5 * band.learning
    if e.specialty == skill.learning then bonus = bonus * (100 + 5 * e.visit.level) // 100 end
    local award = math.clamp(xp * (100 + bonus) // 100, 0, 2147483647)
    if award == 0 or award > e.experienceRoom then return end
    local who, whom, why = api.draw(1, 3), api.draw(1, 3), api.draw(1, 3)
    r.change.experience = award
    r.picture.kind, r.picture.id = 17, award
    r.text = say("es.878.dlg", {person=say("es.878.person" .. who),
        enemy=say("es.878.enemy" .. whom), exp=say("es.878.exp" .. why)})
end

-- Gifts and the choice of recovering loot precede the release story.
return {onAdventureEnd = api.at(767, release)}
