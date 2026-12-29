--!strict
--@script 186
--@option 186
-- WoG 186. A hired Commander can have any class. Choosing the last answer
-- cancels the offer without spending the gold.
local api = require("./api")
local say = require("./text_wog_186").say

local function rules(_: api.CommanderRules, r: api.CommanderRulesResult)
    r.choose = true
    r.title = say("wog.186.title")
    r.automatic = say("wog.186.standart")
    r.cancel = say("wog.186.cancel")
end

return {onCommanderRules=rules}
