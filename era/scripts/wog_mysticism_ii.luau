--!strict
--@script 30
--@option 207
-- WoG 207. Withheld mana returns after the battle.
local api = require("./api")
local say = require("./text_wog_30").say

local function duel(e: api.SkillClash, r: api.SkillClashResult)
    if e.mysticism < 1 then return end
    local percent = 90-10*e.mysticism
    r.sealed = e.mana - e.mana*percent//100
    r.notice = say(148009, {Z1=e.hero, Z3=e.rival, Y1=percent})
end

return {onSkillClash=duel}
