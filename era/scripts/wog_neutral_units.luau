--!strict
--@setting 15
-- WoG 57, 231, 232 and 235. The Difficulty Mod's variant takes priority.
local api = require("./api")
local rules = require("./neutral")
local enabled = api.profile.difficulty_neutrals == nil

local function start(_: api.Scenario,r: api.ScenarioResult,s: number)
    if enabled then
        r.wildStacks=bit32.btest(s,4)
        r.guardGrowth=bit32.btest(s,8)
    end
end
local function wild(e: api.WildStack,r: api.WildStackResult,s: number)
    if enabled and bit32.btest(s,4) then rules.wild(e,r,1,-1) end
end
local function force(e: api.GuardForce,r: api.GuardForceResult,s: number)
    if enabled then rules.force(e,r,s,-1) end
end
local function grow(e: api.GuardGrowth,r: api.GuardGrowthResult,s: number)
    if enabled and bit32.btest(s,8) then rules.growth(e,r,0) end
end
local function refill(e: api.Replenish,r: api.ReplenishResult,s: number)
    if enabled and bit32.btest(s,8) then rules.refill(e,r) end
end
return {onScenario=start,onWildStack=wild,onGuardForce=force,onGuardGrowth=grow,onReplenish=refill}
