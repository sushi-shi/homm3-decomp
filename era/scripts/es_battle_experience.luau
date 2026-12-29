--!strict
--@setting 1
--@option 736=setting 900
--@without 900=0
-- The experience of troops, option 900 of WoG. With setting 1 also ERA Scripts 736:
-- they learn during a battle, by what they strike down, and not with their hero.
-- Fight value is measured across the opposing army.
-- Its change includes breath, splash and returned attacks.
local api = require("./api")
local say = require("./text_es736").say
local progress = require("./rank_progress")

local function start(_: api.Scenario, r: api.ScenarioResult, setting: number)
    r.persistentRanks = true
    r.battleTraining = setting ~= 0
end

-- Only a stack's own attacks and creature spells start a lesson.
-- The target shares the measurement even when the actor is a summon.
local function measure(e: api.BattleAction, r: api.BattleActionResult, setting: number)
    if e.stage ~= "measure" or not e.training or setting == 0 or e.battle.placement then return end
    if e.actor.generation == 0 or e.actor.life ~= "alive" then return end
    r.measure = e.order == "melee" or e.order == "shoot" or e.order == "cast"
end

local function battle(e: api.BattleExperience, r: api.BattleExperienceResult)
    -- A Metamorph keeps the cumulative profile of its original tier.
    -- The current creature and the Blood Dragon threshold set the divisor.
    local p = e.profile
    local factor = (if e.banner == 5 then 3 else 2) * e.rate * p.share
    local divisor = if e.elite then 8 else e.tier
    -- Whole shares and the remainder stay exact even at rate 10000.
    local parts = if e.troops > 0 then e.defeatedShares * factor
        + e.defeated * factor // e.troops else 0
    local gain = parts // (1000 * divisor)
    r.experience = math.clamp(e.experience + gain, 0, p.steps[11])
    r.rank = progress.position(p.steps, r.experience)
    r.promoted = math.min(10, r.rank) > math.min(10, p.rank)
    r.notice = say("es.736.battleLog")
end
-- Surrender keeps the defeated troops and their experience regardless
-- of the attacking hero's ID, their former owner or a bounty payment.
local function transfer(e: api.BattleReward, r: api.BattleRewardResult)
    if e.stage ~= "final" then return end
    if e.training then r.ranks = if e.surrendered then "both" else "survivors" end
end

return { onScenario = start, onBattleAction = api.at(736, measure),
    onBattleExperience = api.at(390, battle), onBattleReward = api.at(390, transfer) }
