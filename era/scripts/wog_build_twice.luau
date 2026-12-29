--!strict
--@setting 1
--@script 53
--@option 228
-- WoG 228. The second building can grant an AI rebate by difficulty.
local api = require("./api")

local function build(e: api.Construction, r: api.ConstructionResult, setting: number)
    r.allowSecond = e.built == 0
    if e.built == 1 and e.ai and setting == 1 then
        for i = 0, 6 do
            r.refund[i] = math.floor(e.prices[i]*(e.difficulty+1)/5)
        end
    end
end

return { onConstruction = build }
