--!strict
--@setting 0
--@script 21
--@option always
-- The Difficulty Mod's own "21 wog - neutral units.erm", which takes the place
-- of the one of WoG. difficulty_options.luau describes the setting. Growth and
-- ranks also work with the WoG options 235 and 231, as in the original.
local api = require("./api")
local conf = require("./difficulty_options")
local windows = require("./difficulty_windows")
local rules = require("./neutral")
local text = require("./text_wog_21")
local has=bit32.btest

-- Days per rank by preset. Zero follows the map difficulty.
local rates = {0,7,5,4,3,1,1}
-- Days for each step of the combat bonuses.
local intervals = {0,42,28,21,14,7,3,1}

local function start(_: api.Scenario,r: api.ScenarioResult)
    r.temporaryRanks=true
    r.guardGrowth=conf.growing(conf.initial)
end

-- Lines 361-375 set every disposition before FU5402 (392-450).
local function scan(e: api.MapScan,r: api.MapScanResult,s: number)
    if (e.stage=="mood" and has(s,8)) or (e.stage=="strength" and conf.size(e.options)>0) then
        rules.selectStacks(r)
    end
end

local function setup(e: api.MapSite,r: api.MapSiteResult,s: number)
    local band=e.monster
    if e.stage=="mood" then
        if has(s,8) and band.mood>0 and band.mood<=15 then
            r.action,r.mood="mood",math.min(10,band.mood+1+api.draw(0,2))
        end
    elseif e.stage=="strength" then
        local vary=has(conf.neutrals(band.options),16)
        rules.wild(band,r,conf.size(band.options),if vary then -4 else 0,if vary then 6 else 0)
    end
end

-- Lines 229-270. The top preset also enables ranks for computer battles.
local function training(e: api.GuardTraining,r: api.GuardTrainingResult)
    r.enabled=conf.training(e.options) and r.neutral and conf.place(e.object,e.subtype)>0
        and (e.human or conf.ranks(e.options)==6)
end

local function rank(e: api.GuardForce,r: api.GuardForceResult,kind: number,officer: boolean)
    local c=e.options
    local preset=conf.ranks(c)
    if kind>0 and not officer and conf.training(c) then
        if preset==6 then r.rank,r.exact=10,true
        elseif e.attacker and kind~=3 then
            r.rank=rules.guardRank(e,rates[preset+1])
            r.exact=r.rank>0
        end
    end
    -- new game difficulty.erm 5159. A rank earned before stays.
    if e.ai and not officer and not (e.unit>=145 and e.unit<=149) and preset>0 and has(conf.guards(c),1024)
        and api.profile.es_battle_experience then
        local divisor=1+math.max(0,e.tier)//2
        r.rank=if preset==6 then 10 else math.min(10,(e.day-1)//rates[preset+1]//divisor)
    end
end

local function force(e: api.GuardForce,r: api.GuardForceResult)
    local c=e.options
    local s=conf.neutrals(c)
    local kind=if e.side==1 and e.neutral then conf.place(e.object,e.subtype) else 0
    local officer=e.unit>=174 and e.unit<=191
    if e.stage=="setup" or e.stage=="joined" then
        rank(e,r,kind,officer)
        if e.stage=="setup" and kind==2 and e.human and officer and e.unit>=183 and e.attacker then
            rules.commander(e,r,conf.banks(c)+1)
            r.info=text.say("157000",{})
            for i=0,14 do
                if has(r.abilities,2^i) then r.info..=text.say(tostring(157001+i),{}) end
            end
        end
        return
    end

    -- FU1000 and Dif_Mod_Static_Boost, for every stack with creatures. Guards get
    -- both after the placement (line 304). An army of a computer player gets the
    -- plain boost there (line 5455) and grows by the day in the first round (314).
    local interval=intervals[conf.stats(c)+1]
    local guarded=e.stage=="placed" and kind>0 and e.human and not e.owned
    local delta,extra=0,0
    if interval>0 and (guarded or e.stage=="round" and e.ai and e.human and has(s,64)) then
        delta=1+e.day//interval
    end
    if guarded or e.stage=="placed" and e.ai and has(conf.ai(c),1024) then extra=conf.boost(c) end
    r.attack,r.defense=delta+extra,delta+extra
    r.percent[0],r.percent[1]=5*delta,5*extra
    if delta>0 and has(s,32) and not (e.unit>=145 and e.unit<=149) then
        if e.day>=85 and interval>=14 and interval<=21 then r.speed+=1 end
        if e.day>=57 and interval<=7 then r.speed+=1 end
        if e.day>=169 and interval<=3 then r.speed+=1 end
    end
end

local function day(e: api.Turn, r: api.TurnResult)
    if conf.growing(e.options) then rules.guardDay(e,r,conf.banks(e.options)) end
end

return {onScenario=start,onMapScan=scan,onMapSite=setup,onGuardForce=force,
    onTurn=api.at(3800,day),onAdventureEnter=api.at(210,rules.enter),
    onGuardTraining=api.at(210,training),
    onWindow=windows.window("difficulty_neutrals"),
    onScreenCommand=windows.screen("difficulty_neutrals"),
    onDifficultyMenu=windows.menu("difficulty_neutrals"),
    onDifficultyStore=windows.store("difficulty_neutrals")}
