--!strict
-- WoG 217. One additional primary skill on a successful roll.
local api = require("./api")

local function setup(_: api.FactionSetup,r: api.FactionSetupResult)
    r.options.learning = true
end

local function train(e: api.ExtraTraining,r: api.ExtraTrainingResult)
    if e.learning>0 and e.roll<=e.learning*15+5 then r.increase=e.primary end
end

return {onFactionSetup=setup,onExtraTraining=train}
