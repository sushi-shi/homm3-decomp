--!strict
--@script 30
--@option 205
-- WoG 205. A daily award while at least two players are left.
local api = require("./api")

local function morning(e: api.LearningDay, r: api.LearningDayResult)
    if e.players >= 2 then r.experience = 100*e.rank end
end

local function setup(_: api.FactionSetup, r: api.FactionSetupResult)
    r.options.learning = true
end

return {onFactionSetup=setup, onLearningDay=morning}
