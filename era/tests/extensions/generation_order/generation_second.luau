--!strict
--@number 7
local api = require("./api")

local function edit(e: api.GenerationEdit, r: api.GenerationEditResult)
    if e.kind == 4 and e.mode == "generate" then
        r.zoneLimit = 5
        r.density = if e.values.value == 999 then 100000 else r.density * 2
    end
end

-- Listening for experience does not opt a profile into persistent ranks.
local function watch(_e: api.BattleExperience, _r: api.BattleExperienceResult)
end

return {onGenerationEdit=edit, onBattleExperience=watch}
