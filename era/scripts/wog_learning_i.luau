--!strict
--@script 75
--@option 217
-- WoG 217. One additional primary skill on a successful roll.
local api = require("./api")
local say = require("./text_wog_75").say

local learning = require("./ids").skill.learning

local function train(e: api.HeroLevel,r: api.HeroLevelResult)
    if e.phase ~= "enter" then return end
    local rank = math.min(e.ranks[learning],3)
    if rank == 0 or api.draw(1,100)>rank*15+5 then return end
    local stat = api.draw(0,3)
    if e.room[stat] == 0 then return end
    r.action, r.gains[stat] = "grant", 1
    r.note = say("wog.217.bonusName",{skillName=e.stats[stat]})
end

return {onHeroLevel=api.at(580, train)}
