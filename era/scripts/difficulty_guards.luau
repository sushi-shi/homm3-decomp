--!strict
--@setting 20979712
--@option always:difficulty_ai
-- Growth of neutral armies, their battles and the rewards of the Difficulty Mod.
local api=require("./api")
local battle=require("./difficulty_battle")
local map=require("./difficulty_map")
local neutral=require("./neutral")
local conf=require("./difficulty_options")
local windows=require("./difficulty_windows")

-- Lines 5293-5330.
local function experience(e:api.BattleResult,r:api.BattleResultResult)
    if e.stage~="experience" or e.simulated then return end
    local percent=if e.computer and not bit32.btest(conf.guards(e.options),2^26)
        then 100 else conf.percent(e.options)
    r.setExperience=true
    r.experience=math.min(e.ceiling,e.experience*percent//100)
end

local function officer(e:api.OfficerStats,r:api.OfficerStatsResult)
    if not api.profile.difficulty_ai then battle.officer(e,r) end
end

return {onVisitor=battle.visitor,onVisitorStats=battle.stats,onGuardTalent=battle.talent,
    onGuardForce=neutral.removeBuffCasts,
    onGuardBuffs=battle.buffs,onOfficerStats=officer,onChallengePrize=battle.prize,
    onTurn=api.at(1300,map.turn),onChallengeWeek=map.week,onStackGrowth=map.stack,onLegion=map.legion,onBankGrowth=map.bank,
    onBattlePrepare=api.at(429,map.karma),
    onNeutralLeader=map.leader,
    onBattleDeploy=api.at(269,map.karmicTroops),
    onBattleReward=api.at(349,map.karmicReward),
    onBattleResult=api.at(480,experience),
    onWindow=windows.window("difficulty_guards"),
    onScreenCommand=windows.screen("difficulty_guards"),
    onDifficultyMenu=windows.menu("difficulty_guards"),
    onDifficultyStore=windows.store("difficulty_guards")}
