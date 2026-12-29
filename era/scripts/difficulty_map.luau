--!strict
--@library
-- "new game difficulty.erm" on the map: higher tiers, growth of wild stacks,
-- armies beyond 4000 creatures, stronger banks, neutral heroes and Karma.
local api=require("./api")
local conf=require("./difficulty_options")
local changes=require("./changes")
local rules=require("./neutral")
local karmic=require("./karmic")
local say=require("./text_dm_new_game_difficulty").say
local has=bit32.btest

-- Lines 2295-2326. The first day changes the tiers, each Monday the numbers.
local function week(e:api.ChallengeWeek,r:api.ChallengeWeekResult)
    local s=conf.guards(e.options)
    r.guards=-1
    if e.options.day~=1 then return end
    r.banks=has(s,512) and conf.size(e.options)>0
    r.promote=has(s,256)
    r.armies=has(s,1+2+4+8+64)
    r.doubled=has(s,8)
    if r.promote or r.doubled then
        r.guards=bit32.band(s,bit32.bnot(256+8))
        -- These choices still count for rewards, as in the window (1516).
        r.reward=if e.options.reward>=0 then e.options.reward else conf.reward(e.options)
    end
end

-- Diff_Funtion_86, lines 2328-2411.
local extra={[0]=10,5,4,3,2,1,1}
local function stack(e:api.StackGrowth,r:api.StackGrowthResult)
    local s,day=conf.guards(e.options),e.options.day
    local n=e.count
    r.unit,r.capDay=e.unit,e.capDay
    if has(s,64) and day>1 then
        local roll=api.draw(0,5)
        if roll==1 and e.unit<=118 and e.upgrades<=e.monsters//20 and e.upgrade>=0 then
            r.unit=e.upgrade
            n=math.min(4000,n)
        end
    end
    -- The day a stack is seen with exactly 4000 creatures starts its growth.
    if has(s,4) and n==4000 and e.capDay==0 then r.capDay=day end
    if has(s,1) and day>1 then n=math.min(4000,n+n*5//100) end
    if has(s,2) and day>1 then n=math.min(4000,n+n*(extra[e.tier] or 0)//100) end
    if has(s,8) then n=math.min(4000,2*n) end
    r.count=n
end

-- On later Mondays the replay must already belong to today's first
-- player. Visit each stack in map order, after the festival and repairs.
local function turn(e:api.Turn,r:api.TurnResult)
    if e.phase~="begin" or not e.first or e.day<=1 or e.weekday~=1 then return end
    local s=conf.guards(e.options)
    if not has(s,1+2+4+8+64) then return end
    if e.subject=="summary" then
        changes.objects(r,54,-1,true)
        r.objects.upgrades=has(s,64)
        -- A legacy save can still have the one-time choice armed.
        r.objects.consumeDoubled=has(s,8)
        if r.objects.consumeDoubled and e.options.reward<0 then r.objects.reward=conf.reward(e.options) end
        return
    end
    local m=e.monster
    if e.subject~="object" or e.site.kind~=54 or m.tier<0 or m.tier>7 or m.noGrowth or m.mood==0 then return end
    local unit=e.site.subtype
    local result:api.StackGrowthResult={unit=unit,count=m.count,capDay=m.capDay}
    stack({options=e.options,unit=unit,count=m.count,tier=m.tier,capDay=m.capDay,upgrade=m.upgrade,
           monsters=e.site.total,upgrades=e.site.replacements},result)
    r.monster.upgrade=result.unit~=unit
    r.monster.recordCap=result.capDay~=m.capDay
    if result.count~=m.count then r.monster.count=result.count end
end

local function single(x:number):number
    return string.unpack("<f",string.pack("<f",x)) :: number
end

-- Dif_Mod_Calc_Stack_Size: a tenth more for each week, in single precision.
local limits={[0]=40000,30000,25000,20000,16000,12000,10000}
local function reached(c:api.Challenge,tier:number,weeks:number):number
    local n,step=4000,single(1.1)
    for _=1,weeks do n=single(n*step) end
    local stage=1+bit32.extract(conf.guards(c),13,2)
    n=math.min(n,1000000)
    if tier>=0 then n=math.clamp(n,4000,limits[math.min(6,tier)]*stage//2) end
    return math.floor(n)
end

local names={4000,6000,10000,16000,20000,40000,100000,200000,500000}
local function legion(e:api.Legion,r:api.LegionResult)
    local c=e.options
    if not has(conf.guards(c),4) or e.capDay<=0 then return end
    local weeks=math.max(0,(c.day-e.capDay)//7)
    if e.slots<0 then
        r.total=reached(c,e.tier,weeks)
    elseif e.slots==0 then
        if weeks<1 or e.count~=4000 then return end
        local n=reached(c,e.tier,weeks)
        for i=#names,1,-1 do
            if n>names[i] then
                r.name=say("Diff_Mod.Legion_1",{size=names[i]})
                return
            end
        end
    elseif api.profile.mixed_neutrals==nil and e.count>=3900 and weeks>=1 then
        r.each=(reached(c,e.tier,weeks)-4000)//e.slots
        r.grown=r.each>0
    end
end

-- difm_BankStartBonus. What does not divide goes on to the next stack.
local function bank(e:api.BankGrowth,r:api.BankGrowthResult)
    local size=conf.size(e.options)
    if size==0 or not has(conf.guards(e.options),512) then return end
    local slots=0
    for i=0,6 do if e.tiers[i]>=0 then slots+=1 end end
    if slots==0 then return end
    local carry=0
    for i=0,6 do
        local tier=e.tiers[i]
        if tier<0 then continue end
        carry+=rules.bonus[size][tier+1]
        r.extra[i],carry=carry//slots,carry%slots
    end
end

-- Tougher Karmic Battles switches WoG's option 38 on (line 2222). Script 40 of WoG
-- doubles its part as long as the choice stands, lines 89 to 271.
local function battles(options:api.Challenge):boolean
    return not api.profile.wog_karmic_battles and conf.karmic(options)
end
local function times(options:api.Challenge):number
    return if has(conf.guards(options),16) then 2 else 1
end
local function karma(e:api.BattlePrepare,r:api.BattlePrepareResult)
    if e.stage=="encounter" and battles(e.options) then karmic.begin(e,r) end
end
local function karmicTroops(e:api.BattleDeploy,r:api.BattleDeployResult)
    if e.stage=="reinforce" and battles(e.options) then karmic.troops(e,r,times(e.options)) end
end
local function karmicReward(e:api.BattleReward,r:api.BattleRewardResult)
    if (e.stage=="defeat" or e.stage=="adventure") and battles(e.options) then
        karmic.reward(e,r,times(e.options))
    end
end

-- "Always a random hero" switches WoG's option 72 on (lines 2225 to 2227). That
-- script draws first and then looks at the switch (6 wog - random hero.erm:61).
local function leader(e:api.NeutralLeader,r:api.NeutralLeaderResult)
    if api.profile.wog_random_hero or not conf.led(e.options) then return end
    rules.leader(r,has(conf.guards(e.options),32))
end
return {leader=leader,week=week,turn=turn,stack=stack,legion=legion,bank=bank,karma=karma,karmicTroops=karmicTroops,karmicReward=karmicReward}
