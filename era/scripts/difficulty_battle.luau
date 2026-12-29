--!strict
--@library
local api=require("./api")
local conf=require("./difficulty_options")
local has,get=bit32.btest,bit32.extract
local buffs={27,28,29,30,31,32,33,36,41,43,44,46,48,49,51,53,55,58}
local banks:{[number]:boolean}={[16]=true,[24]=true,[25]=true,[84]=true,[85]=true}

local function plan(e:api.EncounterPlan,r:api.EncounterPlanResult)
    r.commander=-1
    if not (e.human and e.neutral) then return end
    local s=conf.guards(e.options)
    for i=0,math.min(4,get(s,15,3))-1 do
        r.buffs[i]=buffs[1+e.roll[i]%#buffs]
    end
    local level=e.level
    if not e.free or not has(s,128) or banks[e.object] or level<10 then return end
    local sides=if level>45 then 76 elseif level>35 then 79 elseif level>25 then 83 elseif level>15 then 86 else 100
    if e.roll[4]%sides>=11 then return end
    r.commander=183+e.roll[5]%9
    local week=math.max(1,(e.options.day+6)//7)
    local stats=r.stats
    stats.attack,stats.defense=math.max(0,2*e.attack+week),math.max(0,2*e.defense+week)
    stats.hp=math.clamp((e.health//9+200*level+100*week+50)//2,1,5000000)
    stats.speed=level//10+1+e.roll[6]%2
    for _,threshold in {500000,1000000,5000000} do
        if stats.hp>=threshold then stats.speed+=1 end
    end
    stats.low=e.health//275+5*level+5+e.roll[7]%31
    stats.high=e.health//200+5*level+31+e.roll[8]%56
    r.protections[0]=30+e.roll[9]%4
    if level>=25 then r.protections[1]=30+e.roll[10]%4 end
    if level>=35 then r.protections[2]=30+e.roll[11]%4 end
    if level>=25 and e.roll[12]%3>=1 then r.protections[3]=28 end
    if level>=30 and e.roll[12]%3<=1 then r.protections[4]=27 end
end

-- All 30 entries of Anzahl_Abilities_List, including the second Deflect.
-- Cast chances are indexed by spell order in the before/after-hit hooks.
local function perk(t:api.GuardTalents,n:number)
    if n==1 then t.doubleStrike=true
    elseif n<=3 then t.block=30
    elseif n==4 then t.opening[0]=50 -- Ice Bolt
    elseif n==5 then t.follow[0]=100 -- Dispel helpful spells
    elseif n==6 then t.flight=true
    elseif n==7 then t.charge=true
    elseif n==8 then t.free=true
    elseif n==9 then t.deathBlow=100
    elseif n==10 then t.copy=25 -- summon a quarter-strength clone each round
    elseif n==11 then t.returns=true
    elseif n==12 then t.follow[1]=75 -- Magic Arrow
    elseif n==13 then t.close=true
    elseif n==14 then t.breath=true
    elseif n==15 then t.sweep=true
    elseif n==16 then t.melee=true
    elseif n==17 then t.rebirth=true
    elseif n==18 then t.opening[1]=50 -- Magic Arrow
    elseif n==19 then t.follow[2]=50 -- Magic Arrow
    elseif n==20 then t.follow[3]=25 -- Fireball
    elseif n==21 then t.follow[4]=50 -- Sorrow
    elseif n==22 then t.opening[2]=50 -- Misfortune
    elseif n==23 then t.opening[3]=50 -- Weakness
    elseif n==24 then t.mental=true
    elseif n==25 then t.follow[5]=20 -- Paralyze
    elseif n==26 then t.follow[6]=25 -- Lightning Bolt
    elseif n==27 then t.earth=true
    elseif n==28 then t.aura=30 -- Protection from Air
    elseif n==29 then t.absorb=50
    else t.resist=30 end
end

local function abilities(e:api.GuardTraining,r:api.GuardTrainingResult,count:number)
    local id=e.unit
    if count==0 or not e.ranked or id>=145 and id<=149 or id==122 or id==124 or id==126 or id==128 or id>=174 and id<=191 or id>=160 and id<=163 then return end
    local candidates={}
    for n=1,30 do
        if n==17 and e.casts>3 or (n==13 or n==16) and e.shots<=0 then continue end
        table.insert(candidates,n)
    end
    for i=1,math.min(4,count) do
        local pick=1+e.roll[i-1]%#candidates
        local n=candidates[pick]
        table.remove(candidates,pick)
        perk(r.talents,n)
    end
end

local function scale(x:number,percent:number):number
    return math.min(2147483647,x*percent//100)
end

local function train(e:api.GuardTraining,r:api.GuardTrainingResult)
    local s=conf.guards(e.options)
    local t,a,base=r.stats,e.stats,e.mirror
    t.attack,t.defense,t.hp,t.low,t.high,t.speed=a.attack,a.defense,a.hp,a.low,a.high,a.speed
    if e.ai and e.commander then
        local level=conf.level(e.options)
        if level==0 then return end
        local divisor=if conf.paid(e.options) then 1 else 2
        t.attack+=({8,9,10,14,18})[level]//divisor
        t.defense+=(5+5*level)//divisor
        t.hp=math.max(1,scale(a.hp,(150+50*level)//divisor))
        local damage=(125+25*level)//divisor
        t.low,t.high=scale(a.low,damage),scale(a.high,damage)
        r.clear=true
        return
    end
    if not e.neutral then return end
    if (e.commander or e.companion) and base.hp>0 and has(conf.ai(e.options),512) then
        if e.commander then
            t.attack=scale(base.attack,20+e.roll[0]%111)
            t.defense=scale(base.defense,20+e.roll[1]%111)
            t.hp=math.max(1,scale(base.hp,30+e.roll[2]%111))
            local damage=40+e.roll[3]%121
            t.low,t.high=scale(base.low,damage),scale(base.high,damage)
            t.speed=math.max(4,scale(base.speed,30+e.roll[4]%61)+1)
        else
            t.attack+=scale(base.attack,30+e.roll[0]%71)
            t.defense+=scale(base.defense,30+e.roll[1]%71)
            t.hp+=scale(base.hp,40+e.roll[2]%81)
            t.low+=scale(base.low,50+e.roll[3]%81)
            t.high=math.max(t.low,a.high+scale(base.high,50+e.roll[4]%101))
            t.speed+=1
        end
    end
    for i=0,3 do
        local spell=e.buffs[i]
        if spell==43 and e.shots>0 then spell=44
        elseif spell==44 and e.shots==0 then spell=43 end
        if e.undead then
            if spell==41 then spell=46 elseif spell==48 then spell=51 elseif spell==49 then spell=27 end
        end
        r.buffs[i]=spell
    end
    if not e.commander and not e.companion then abilities(e,r,get(s,18,3)) end
    r.clear=has(s,2048)
end

local function score(c:api.Challenge):number
    local s=conf.guards(c)
    local total=0
    for i,points in {5,5,3,10,3,4,4,3,10} do
        if has(s,2^(i-1)) then total+=points end
    end
    total+=({3,7,15,20})[math.min(4,get(s,15,3))] or 0
    total+=({3,10,15,25})[math.min(4,get(s,18,3))] or 0
    local level=conf.scale()
    total+=({3,6,15,25,30,35})[level] or 0
    total+=({3,7,10,12,0,35})[level] or 0
    total+=({3,5,7,13,23,23})[level] or 3
    if has(conf.ai(c),512) then total+=3 end
    if has(api.profile.difficulty_neutrals or 0,16) then total+=2 end
    total+=3*math.min(10,get(api.profile.difficulty_neutrals or 0,7,4))
    return total+math.max(0,100-conf.percent(c))//10
end

local function prize(e:api.ChallengePrize,r:api.ChallengePrizeResult)
    local level=e.level
    r.primary,r.resource=-1,-1
    if e.commander then
        r.text="{Victory over a neutral Commander}"
        local pick=e.roll[0]%5
        if pick<=1 then
            local base=1+level//5
            r.resource=e.roll[1]%7
            r.count=if r.resource==6 then base*750+1000+e.roll[2]%1501 else base+1+e.roll[2]%4
        elseif pick==2 then r.primary=e.roll[1]%4
        else r.experience=math.min(15000000,e.experience)//5//100*15+3000 end
        return
    end
    if not has(conf.guards(e.options),4096) then return end
    local chance=score(e.options)
    r.chance=chance
    if e.roll[0]%101>chance then return end
    local pick=e.roll[1]%(if chance>=75 then 9 elseif chance>=60 then 8 else 7)
    r.text="{Extra battle reward}"
    if pick<=2 then
        local base=level//8+1+(if chance>=100 then 3 else 0)+(if chance>=120 then 2 else 0)
        r.resource=e.roll[2]%7
        r.count=if r.resource==6 then base*500+100+e.roll[3]%1001 else base+e.roll[3]%3
    elseif pick==3 then r.primary=e.roll[2]%4
    elseif pick<7 then
        local xp=level*300
        if level>=30 then xp*=2 end
        if level>=40 then xp*=2 end
        if level>=50 then xp*=4 end
        if chance>=100 then xp=xp*125//100 end
        if chance>=120 then xp=xp*120//100 end
        r.experience=math.min(15000000,xp)
    elseif e.roll[2]%2==0 then
        if pick==7 and e.book then r.spell=math.min(4,2+e.wisdom)
        elseif pick==8 then r.artifact=if e.roll[3]%3==2 then 4 else 2 end
    end
end
return {plan=plan,train=train,prize=prize}
