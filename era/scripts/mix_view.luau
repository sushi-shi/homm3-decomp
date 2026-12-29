--!strict
--@setting 0
--@option ?
-- "implement new options.erm". 0 the usual window with an estimate,
-- 1 with the number, 2 the mixed army with numbers.
local api = require("./api")
local f = require("./framework")
local mix = require("./mix_api")

local function view(e:api.MixView,r:api.MixViewResult,setting:number)
    -- The copy in the Difficulty Mod has options of its own.
    if e.hint or r.hide or e.rules.chosen then return end
    r.exact,r.single=setting~=0,setting~=2
    if r.single then
        local count=e.count*mix.settings(e.rules).scale//100
        r.text=(if r.exact then tostring(count) else f.fuzzy(count,"words")).." "..e.name
    else
        r.text=mix.roster(e,true)
    end
end

return {onMixView=view}
