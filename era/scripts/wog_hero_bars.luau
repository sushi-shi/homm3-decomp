--!strict
--@setting 3
--@script 53
--@option everywhere 25 179
-- WoG 25 and 179: a right click on the movement or the spell point bar of a hero. The bits of the
-- setting are the two bars.
-- The library enables both bars. A custom profile can request either bar alone.
local api = require("./api")
local say = require("./text_wog_53").say

local function bar(e: api.HeroBar, r: api.HeroBarResult, setting: number)
    if not bit32.btest(setting, if e.spells then 2 else 1) then return end
    local option = if e.spells then "wog.179." else "wog.25."
    r.text = say(option .. "msg", {heroName = e.name,
        visited = say(option .. (if e.visited then "visited1" else "visited0"))})
    if not e.spells then r.label = say("wog.25.artName", {movement = e.points}) end
end

return { onHeroBar = bar }
