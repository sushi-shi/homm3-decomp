--!strict
-- WoG 207. Withheld mana returns after the battle.
local api = require("./api")

local function duel(e: api.SkillClash,r: api.SkillClashResult)
    if e.mysticism>0 then
        r.sealed=e.mana-e.mana*(90-10*e.mysticism)//100
    end
end

return {onSkillClash=duel}
