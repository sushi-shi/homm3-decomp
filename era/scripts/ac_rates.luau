--!strict
--@library
-- The first three ranks plug into the game's existing factor methods. The two
-- higher ones live in the campaign's Career record. Percentages are whole.
local api = require("./api")
local say = require("./text_ac_advanced_classes_skills").say
local monster = require("./ids").object.monster
local ranks: {[number]: {number}} = {
    [0]={25,60,75,75,75}, [1]={10,25,50,65,75}, [2]={15,20,25,30,35},
    [3]={1,2,3,4,5}, [4]={20,24,28,32,35}, [5]={20,30,40,80,100},
    [6]={1,2,3,4,5}, [7]={3,4,5,5,5}, [8]={5,10,15,20,25},
    [9]={1,2,3,4,5}, [10]={50,75,100,150,200}, [11]={50,65,75,85,100},
    -- The final factor, including buildings and worn relics, is halved.
    [12]={10,20,30,40,50}, [13]={250,500,750,1000,2000},
    [18]={3,4,5,7,10}, [19]={1,1,2,3,4}, [20]={50,100,150,250,500},
    [21]={20,30,40,60,75}, [22]={10,20,30,35,40}, [23]={5,10,15,20,25},
    [24]={25,50,75,100,125}, [25]={10,20,30,40,50}, [26]={10,15,20,25,30},
    [27]={30,50,75,150,250},
}

local function canRaise(rank:number, row:number):boolean
    return row>=1 and row<=5 and rank>=math.min(5,row+2)
end

-- 5199. All five alternatives are visible. If the hero lacks the rank,
-- choosing one restores the ordinary creature, also with the cloak.
local function undead(e: api.HeroCommand, r: api.HeroCommandResult, flags:number)
    if e.view~="details" or e.control~="skill" or e.skill~=12 or not e.interactive or
        e.mastery==0 or not bit32.btest(flags,4) or e.value<0 or e.value>196 then return end
    if e.phase=="start" then
        r.action="choose"
        r.prompt=say("AC_Misc.Necromancy_Text")
    elseif e.phase=="input" and e.amount>=1 and e.amount<=6 then
        r.action="preference"
        if canRaise(e.mastery,e.amount-1) then r.amount=e.amount-1 end
    else
        return
    end
    r.count,r.cancel=7,6
    local name=api.name("units",e.value)
    for i,key in {1,3,5,15,16,17} do
        r.choices[i-1].label=say("AC_Misc.Necromancy_Creature_"..key,{mon=name})
    end
    r.choices[r.cancel].label=say("era.buttons.cancel")
end

local function rates(e: api.SkillRules,r: api.SkillRulesResult,flags: number)
    local n=e.rank
    for skill,row in ranks do r.skill[skill]=row[n] or 0 end
    r.specialist=3
    r.aim,r.unity=math.max(0,n-2),math.max(0,n-2)
    r.manaPercent=({5,6,7,8,10})[n] or 0
    -- Ammo Supply has three ranks. Land movement also requires the Cart.
    r.movementSupplies=({100,200,300})[n] or 0
    r.manaSupplies=({2,5,20})[n] or 0
    r.minLand=if n==5 then 1900 elseif n==4 then 1700 else 0
    r.deploy=bit32.btest(flags,64)
    r.raiseOther=bit32.btest(flags,4)
    for i,unit in {58,60,62,64,66} do
        if canRaise(n,i) then
            r.undead[i]=unit
            r.raiseRate[i]=({80,55,30,25,15})[i]
        end
    end
    r.teach=if n==5 then 5 elseif n>0 then math.min(4,n+1) else 0
    r.learn=if n>0 then math.min(5,n+1) else 0
end

-- 4270-4355. Ordinary recovery precedes guild refills. The separate
-- morning gain uses whole percentages and the items in physical slots.
local function recover(e: api.ManaRecovery, r: api.ManaRecoveryResult)
    if e.phase=="rate" or e.phase=="before" then return end
    r.mode="supplement"
    if e.phase=="rules" then return end
    if e.phase=="ordinary" then
        local n=if e.mysticism==0 or e.specialist then 1 else 0
        if e.charm then n+=1 end
        if e.talisman then n+=2 end
        if e.orb then n+=3 end
        r.rate=n
        return
    end
    -- The hero window includes both the ordinary point and relics.
    local display=e.phase=="display"
    local n=1+e.flat+e.maximum*e.percent//100+e.supply
    if e.charm then n+=if display then 4 else 3 end
    if e.talisman then n+=if display then 6 else 4 end
    if e.orb then n+=if display then 8 else 5 end
    if e.well then n+=(if display then 200 else 194)+e.maximum//5 end
    if e.specialist then n+=e.level//2 end
    if display then
        r.rate=n+1
    else
        if e.mysticism>0 then n+=1 end
        r.mana=math.max(e.mana,math.min(32767,e.maximum,e.mana+n))
    end
end

local function costs(e: api.TerrainCost,r: api.TerrainCostResult)
    -- Snow, swamp, rough ground and lava cost a Pathfinding specialist less.
    if e.pathfinder>=0 and (e.surface==3 or e.surface==4 or e.surface==5 or e.surface==7) then
        r.cost[3]=95-e.pathfinder//2
    end
end

-- The Diplomacy option keeps compliant stacks. Set every other
-- disposition only after both passes of script 21 have finished.
local function scan(e: api.MapScan,r: api.MapScanResult,flags: number)
    if e.stage=="diplomacy" and not bit32.btest(flags,256) then
        r.count,r.kinds[0]=1,monster
    end
end

local function setup(e: api.MapSite,r: api.MapSiteResult)
    if e.stage=="diplomacy" and e.monster.mood~=0 then r.action,r.mood="mood",10 end
end

return {value=ranks,rates=rates,costs=costs,undead=undead,recover=recover,scan=scan,setup=setup}
