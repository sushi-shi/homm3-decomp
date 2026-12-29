--!strict
--@setting 15
--@script 21
--@option 57&1 231&2 232&4 235&8
-- WoG 57, 231, 232 and 235. The Difficulty Mod's variant takes priority.
local api = require("./api")
local rules = require("./neutral")
local text = require("./text_wog_21")
local conf = require("./difficulty_options")
local enabled = api.profile.difficulty_neutrals == nil

local function start(_: api.Scenario,r: api.ScenarioResult,s: number)
    if enabled then
        r.temporaryRanks=true
        r.guardGrowth=bit32.btest(s,8)
    end
end
local function scan(e: api.MapScan,r: api.MapScanResult,s: number)
    if enabled and e.stage=="strength" and bit32.btest(s,4) then rules.selectStacks(r) end
end

local function setup(e: api.MapSite,r: api.MapSiteResult,s: number)
    if enabled and e.stage=="strength" and bit32.btest(s,4) then rules.wild(e.monster,r,1,0,4) end
end
-- Lines 219-246. Option 900 is on even before the first week gives
-- guards a rank. The Difficulty Mod replaces this whole script.
local function training(e: api.GuardTraining,r: api.GuardTrainingResult,s: number)
    if enabled then
        r.enabled=e.human and bit32.btest(s,2) and r.neutral and conf.place(e.object,e.subtype)>0
    end
end
local function force(e: api.GuardForce,r: api.GuardForceResult,s: number)
    if e.stage=="placed" or e.stage=="round" then return end
    -- Script 6 can give wandering monsters a hero without clearing OB54's encounter.
    if not enabled or e.side~=1 or not e.neutral or not e.attacker or e.summoned then return end
    local kind=conf.place(e.object,e.subtype)
    if kind==0 then return end
    -- Only the nine defending Commanders can lead a bank.
    local commander=e.unit>=174 and e.unit<=191
    local officer=kind==2 and e.unit>=183 and commander
    if officer and e.stage=="setup" then
        rules.commander(e,r,1)
        r.info=text.say("157000",{})
        for i=0,14 do
            if bit32.btest(r.abilities,2^i) then r.info..=text.say(tostring(157001+i),{}) end
        end
    end
    if bit32.btest(s,2) and kind~=3 and not commander then
        r.rank=rules.guardRank(e,0)
        r.exact=r.rank>0
    end
    -- Option 57 applies to every eligible stack as it enters the fight.
    -- The host adds these points after setting the rank, including rank zero.
    if not bit32.btest(s,1) then return end
    if not officer then
        local delta=math.floor(e.day/4)+1
        r.attack,r.defense,r.fifteenths=delta,delta,delta
    end
    r.bless,r.precision=e.living,e.shooter
    local cast=rules.specific[e.unit]
    if cast then r.extra,r.mastery=cast[1],cast[2] end
    r.mind=e.tier==6
    r.fire=(r.mind and e.faction==3) or e.unit==153
end
local function day(e: api.Turn, r: api.TurnResult, setting: number)
    if enabled and bit32.btest(setting,8) then rules.guardDay(e,r,0) end
end

local function enter(e: api.AdventureEnter, r: api.AdventureEnterResult)
    if enabled then rules.enter(e,r) end
end

return {onScenario=start,onMapScan=scan,onMapSite=setup,onGuardForce=force,
    onTurn=api.at(3800,day),onAdventureEnter=api.at(210,enter),
    onGuardTraining=api.at(200,training)}
