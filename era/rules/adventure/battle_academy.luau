--!strict
local C = require("../api/catalog")
local Lessons = require("./daily_lessons")
local words = require("../api/text").battle_academy

return Lessons.school("battle_academy", C.landmark.battleAcademy, false, words)
