--!strict
--@option 731
-- ERA Scripts 731. A row is the six equally likely draws for a hero class.
local api = require("./api")
local attack, defense, power, knowledge = 0, 1, 2, 3
local draws = {
    { attack, attack, defense, defense, power, knowledge },
    { attack, defense, power, power, knowledge, knowledge },
    { attack, defense, defense, defense, power, knowledge },
    { defense, defense, power, knowledge, knowledge, knowledge },
    { attack, defense, power, power, knowledge, knowledge },
    { defense, power, power, knowledge, knowledge, knowledge },
    { attack, attack, defense, defense, power, knowledge },
    { attack, defense, power, power, knowledge, knowledge },
    { attack, defense, defense, power, power, knowledge },
    { attack, power, power, knowledge, knowledge, knowledge },
    { attack, attack, defense, defense, power, knowledge },
    { attack, power, power, power, knowledge, knowledge },
    { attack, attack, attack, attack, power, knowledge },
    { attack, attack, defense, power, power, knowledge },
    { defense, defense, defense, defense, power, knowledge },
    { defense, defense, power, power, knowledge, knowledge },
    { attack, attack, attack, defense, power, knowledge },
    { power, power, power, knowledge, knowledge, knowledge },
}

local function level(e: api.HeroLevel, r: api.HeroLevelResult)
    if e.phase ~= "award" then return end
    if e.human or api.draw(0, 3) >= e.difficulty or not e.owned then return end
    local stat = draws[e.profession + 1][api.draw(0, 5) + 1]
    if e.room[stat] > 0 then r.action, r.gains[stat] = "grant", 1 end
end

return { onHeroLevel = api.at(450, level) }
