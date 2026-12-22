--!strict
--@setting 20979712
-- Neutral growth, opening armies, battle rewards and final experience.
local api=require("./api")
local battle=require("./difficulty_battle")
local map=require("./difficulty_map")
local conf=require("./difficulty_options")

local function experience(e:api.DifficultyExperience,r:api.DifficultyExperienceResult)
    r.experience=e.experience
    if e.computer and not bit32.btest(conf.guards(e.options),2^26) then return end
    r.experience=math.min(2147483647,e.experience*conf.percent(e.options)//100)
end

local function menu(e:api.DifficultyMenu,r:api.DifficultyMenuResult)
    if not api.profile.difficulty_ai then conf.menu(e,r) end
end

local function training(e:api.GuardTraining,r:api.GuardTrainingResult)
    if not api.profile.difficulty_ai then battle.train(e,r) end
end

return {onEncounterPlan=battle.plan,onGuardTraining=training,onChallengePrize=battle.prize,
    onChallengeWeek=map.week,onStackGrowth=map.stack,onBankGrowth=map.bank,
    onKarma=map.karma,onNeutralLeader=map.leader,
    onDifficultyExperience=experience,onScreenInput=conf.screen,onDifficultyMenu=menu}
