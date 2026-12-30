--!strict
local Lessons = require("./daily_lessons")
local Site = require("../api/site")
local words = require("../api/text").school_of_wizardry

return Lessons.school("school_of_wizardry", Site.landmark.schoolOfWizardry, true, words)
