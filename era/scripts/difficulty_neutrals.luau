--!strict
--@setting 2
-- Difficulty Mod's alternative neutral units. Low three bits select a preset.
-- Bits 3..6 add aggression, size variance, speed and scaling for AI armies.
-- Bits 7..10 set the static bonus (0..10).
local api = require("./api")
local rules = require("./neutral")

local function level(s: number): number
    return math.min(6,bit32.band(s,7))
end
local function start(_: api.Scenario,r: api.ScenarioResult,s: number)
    r.wildStacks=level(s)>0 or bit32.btest(s,8)
    r.guardGrowth=true
end
local function wild(e: api.WildStack,r: api.WildStackResult,s: number)
    rules.wild(e,r,level(s),s)
end
local function force(e: api.GuardForce,r: api.GuardForceResult,s: number)
    rules.force(e,r,15,s)
end
local function grow(e: api.GuardGrowth,r: api.GuardGrowthResult,s: number)
    rules.growth(e,r,level(s))
end
return {onScenario=start,onWildStack=wild,onGuardForce=force,onGuardGrowth=grow,onReplenish=rules.refill}
