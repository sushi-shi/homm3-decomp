--!strict
local Lessons = require("./daily_lessons")
local Site = require("../api/site")
local words = require("../api/text").battle_academy

return Lessons.school("battle_academy", Site.landmark.battleAcademy, false, words)
