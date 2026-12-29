--!strict
--@setting 10
-- WoG 229, custom profile.
local api = require("./api")

local function rates(_: api.TrainingRates, r: api.TrainingRatesResult, value: number)
    r.rates.garrison=math.clamp(value,0,10000)
end

return {onTrainingRates=rates}
