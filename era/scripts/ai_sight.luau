--!strict
--@library
-- New maps and old saves start at 32000. Only a configured Human AI
-- limit needs to survive changes to the INI. Keep its saved keys (1 for
-- Human AI, 3 with GEM). Key 2 held a previous map's limit under GEM.
local api = require("./api")

local function distance(r: api.ScenarioResult, radius: number)
    local gem = api.profile.gem_fixes ~= nil
    if api.profile.es_hostile_ai ~= nil then
        r.searchDistance = 64000
        r.searchSlot = 0
    else
        r.searchDistance = if gem and radius <= 4096 then 32000 else radius
        if api.profile.human_ai ~= nil then
            r.searchSlot = if gem then 3 else 1
        end
    end
end

return { distance = distance }
