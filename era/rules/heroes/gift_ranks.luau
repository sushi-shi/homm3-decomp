--!strict
-- The rank that counts for gifts which grow with a skill and know nothing of a
-- Master. A class system that saves such ranks has gifts of its own for them.
-- Without one a rule can let an Expert count as more, see "rank" of HeroNumber.
local C = require("../api/catalog")
local W = require("../api/world")

local function rank(hero: W.Hero, skill: C.Skill): C.Mastery
    return if W.game.rules.skillRanks > C.mastery.expert then hero:skill(skill) else hero:rank(skill)
end

return table.freeze({rank = rank})
