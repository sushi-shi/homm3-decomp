--!strict
-- WoG 186. Pick one of nine classes on hire. Cancelling leaves the gold intact.
local api = require("./api")
local function rules(_: api.CommanderRules, r: api.CommanderRulesResult)
    r.choose = true
end
return {onCommanderRules=rules}
