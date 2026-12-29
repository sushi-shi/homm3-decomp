--!strict
--@setting 10
--@script 78
--@option -
-- WoG 229. Part of the custom profile, setting 7 of wog_ai_experience.
local api = require("./api")

local function rates(_: api.TrainingRates, r: api.TrainingRatesResult, value: number)
    if api.profile.wog_ai_experience == 7 then r.rates.garrison = math.clamp(value, 0, 10000) end
end

return {onTrainingRates = rates}
