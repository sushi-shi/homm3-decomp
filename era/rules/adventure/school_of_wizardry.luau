--!strict
local C = require("../api/catalog")
local Lessons = require("./daily_lessons")
local words = require("../api/text").school_of_wizardry

return Lessons.school("school_of_wizardry", C.landmark.schoolOfWizardry, true, words)
