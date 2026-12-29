--!strict
--@builtin
local api = require("./api")
local progress = require("./rank_progress")
local movement = require("./rank_movement")
local rows = require("./rank_rows")
local gains = require("./rank_bonuses")
local object = require("./ids").object

-- A garrison pass may belong to a player. Claimed towns and mines
-- are regular defenders, even at the hardest neutral preset.
local function guards(e: api.GuardTraining, r: api.GuardTrainingResult)
    r.neutral = not e.townOwned and (not e.owned or e.object == object.garrison)
end

-- WoG starts with map difficulty. Launcher choices can replace individual
-- rates, then an answer saved for this particular map takes precedence.
local function rates(e: api.TrainingRates, r: api.TrainingRatesResult)
    local difficulty = e.difficulty
    r.rates.army = (difficulty + 1) * 100
    r.rates.garrison = if difficulty == 0 then 10 else difficulty * 25
    r.rates.base = if difficulty == 0 then 50 else difficulty * 100
    r.rates.human = 100
end

-- A garrison shares everything the player's heroes earned before
-- applying each stack's ceiling. A newly hired hero brings a baseline too.
local function budget(e: api.TrainingBudget, r: api.TrainingBudgetResult)
    local limit, total = 2147483647, 0
    for hero = 0,155 do
        if not e.owned[hero] then continue end
        local change = e.current[hero] - e.baseline[hero] + e.rates.base
        local gain = math.max(0, change * e.rates.army // 100)
        r.army[hero] = math.min(limit, gain)
        -- Even the smallest positive percentage saturates beyond here.
        total = math.min(limit * 100, total + gain)
    end
    r.garrison = math.min(limit, total * e.rates.garrison // 100)
end

return {
    onGuardTraining=api.at(1000, guards),
    onCreatureRanks=api.at(1000, rows.selectRows),
    onStackBonuses=api.at(1000, gains.bonuses),
    onTrainingBudget=api.at(1000, budget),
    onTrainingRates=api.at(1000, rates),
    onStackProfile=api.at(1000, progress.profile),
    onStackChange=api.at(1000, movement.change),
    onStackTraining=api.at(1000, progress.training),
}
