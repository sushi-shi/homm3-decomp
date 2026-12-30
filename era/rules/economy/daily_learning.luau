--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local W = require("../api/world")

-- As long as somebody is left to play against and the map lets the hero rise.
local function lessons(e: E.TurnStarted, _: E.TurnStartedResult)
    local player, game = e.player, W.game
    if not player or game.day <= 1 or #game.players < 2 then return end
    local learning = C.skill.learning
    for _, hero in ipairs(player.allHeroes) do
        -- Whoever chose a career can know more than an Expert. The Masters of
        -- Advanced Classes count as Experts here.
        local rank: C.Mastery = if game.rules.skillRanks > C.mastery.expert then hero:skill(learning)
            else hero:rank(learning)
        local gain = math.min(2147483647 - hero.experience, 100 * rank)
        if gain > 0 and hero.experienceRoom > 0 then hero:addExperience(gain) end
    end
end

return table.freeze({lessons = lessons})
