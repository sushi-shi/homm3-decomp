--!strict
--@setting -1
-- ERA Scripts 878. The default uses the five percentages in option 878.ini.
local api = require("./api")
local text = require("./english").es878
local format = require("./messages").format
local person = {text.person1, text.person2, text.person3}
local enemy = {text.enemy1, text.enemy2, text.enemy3}
local story = {text.exp1, text.exp2, text.exp3}

local function release(e: api.Encounter, r: api.EncounterResult, setting: number)
    if e.outcome ~= "released" or not e.human then return end
    local percent = if setting < 0 then 100 - 20 * e.difficulty else math.min(setting, 1000)
    local xp = e.count * e.hp * percent // 100
    local bonus = 5 * e.learning
    if e.specialist then bonus = bonus * (100 + 5 * e.level) // 100 end
    r.experience = math.clamp(xp * (100 + bonus) // 100, 0, 2147483647)
    r.story = format(text.dlg, {person=person[e.phrase%3 + 1], enemy=enemy[e.phrase//3%3 + 1],
        exp=story[e.phrase//9 + 1]})
end

return { onEncounter = release }
