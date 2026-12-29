--!strict
--@library
-- "new game difficulty.erm" in battle: the visiting Battle Commander, random
-- buffs and abilities of neutral creatures, stronger Commanders and henchmen,
-- and the rewards.
local api=require("./api")
local conf=require("./difficulty_options")
local say=require("./text_dm_new_game_difficulty").say
local has,get=bit32.btest,bit32.extract

-- Lines 3288-3322. Each step of the hero's level draws again; the last counts.
local function visitor(e:api.Visitor,r:api.VisitorResult)
    r.commander=-1
    local level=e.level
    if not has(conf.guards(e.options),128) or level<10 then return end
    local roll=api.draw(0,99)
    for _,step in {{15,85},{25,82},{35,78},{45,75}} do
        if level>step[1] then roll=api.draw(0,step[2]) end
    end
    if roll>=11 then return end
    r.commander=183+api.draw(0,8)
    if e.officer>=0 then r.commander=e.officer end
    r.text=say("Diff_Mod.Be_carefull")
end

-- Diff_Funtion_92, lines 3217-3262.
local function stats(e:api.VisitorStats,r:api.VisitorStatsResult)
    local level,week=e.level,(e.options.day+6)//7
    local s=r.stats
    s.attack,s.defense=2*e.attack+week,2*e.defense+week
    s.speed=level//10+1+api.draw(0,1)
    s.hp=(e.health//9+200*level+100*week+50)//2
    s.low=e.health//275+5*level+5+api.draw(0,30)
    s.high=e.health//200+5*level+31+api.draw(0,55)
    if s.hp<=0 or s.hp>5000000 then s.hp=5000000 end
    for _,threshold in {500000,1000000,5000000} do
        if s.hp>=threshold then s.speed+=1 end
    end
    r.protections[0]=30+api.draw(0,3)
    if level>=25 then r.protections[1]=30+api.draw(0,3) end
    if level>=35 then r.protections[2]=30+api.draw(0,3) end
    local shield=api.draw(0,2)
    if level>=25 and shield>=1 then r.protections[3]=28 end
    if level>=30 and shield<=1 then r.protections[4]=27 end
end

-- Lines 2803-2895. era_challenge.cpp holds the list of the 30 abilities.
local REBIRTH=17
local shooting:{[number]:boolean}={[13]=true,[16]=true}
local function talent(e:api.GuardTalent,r:api.GuardTalentResult)
    local count,id=conf.abilities(e.options),e.unit
    -- The script turns stack experience on for fights with guards.
    if count==0 or not (conf.place(e.object,e.subtype)>0 or api.profile.es_battle_experience) then return end
    if id==122 or id==124 or id==126 or id==128 or id>=145 and id<=149 or
        id>=160 and id<=163 or id>=174 and id<=191 then return end
    local room=e.room
    if room==0 then return end
    local list:{number}={}
    for n=1,30 do
        if n==REBIRTH and e.casts>3 or shooting[n] and e.shots<=0 then continue end
        if not has(e.owned,2^(n-1)) then table.insert(list,n) end
    end
    for i=1,#list-1 do
        local k=api.draw(i,#list)
        list[i],list[k]=list[k],list[i]
    end
    for i=0,count-1 do
        if #list==0 or room==0 then return end
        r.picks[i]=table.remove(list) or 0
        room-=1
    end
end

-- Lines 2750-2790. Shooters and the undead get another spell in place of some.
-- Draw once for the army, then adapt that same spell to each recipient.
local spells={27,28,29,30,31,32,33,36,41,43,44,46,48,49,51,53,55,58}
local grave:{[number]:number}={[41]=46,[42]=28,[48]=51,[49]=27}
local function buffs(e:api.GuardBuffs,r:api.GuardBuffsResult)
    r.count=math.min(4,get(conf.guards(e.options),15,3))
    for i=0,r.count-1 do
        local drawn=spells[1+api.draw(0,17)]
        for stack=0,e.stacks-1 do
            local spell=drawn
            if spell==43 and e.shooter[stack] then spell=44
            elseif spell==44 and not e.shooter[stack] then spell=43 end
            if e.undead[stack] then spell=grave[spell] or spell end
            r.buffs[stack*4+i]=spell
        end
    end
end

local function percent(x:number,share:number):number
    return math.clamp(x*share//100,0,2147483647)
end

local function officer(e:api.OfficerStats,r:api.OfficerStatsResult)
    local t,a,own=r.stats,e.stats,e.mirror
    t.attack,t.defense,t.hp,t.low,t.high,t.speed=a.attack,a.defense,a.hp,a.low,a.high,a.speed
    if e.ai then
        -- Lines 3134-3213, the Commander of a computer player's hero.
        local level=conf.level(e.options)
        if level==0 then return end
        local divisor=if conf.paid(e.options) then 1 else 2
        t.attack+=({8,9,10,14,18})[level]//divisor
        t.defense+=(5+5*level)//divisor
        t.hp=percent(a.hp,(150+50*level)//divisor)
        local damage=(125+25*level)//divisor
        t.low,t.high=percent(a.low,damage),percent(a.high,damage)
        r.clear=true
        return
    end
    if not has(conf.ai(e.options),512) or own.hp<1 or own.speed<1 then return end
    if e.commander then
        -- Lines 4989-5029. Nothing remains of the Commander's own numbers.
        if e.visited then return end
        t.attack=percent(own.attack,20+api.draw(0,110))
        t.defense=percent(own.defense,20+api.draw(0,110))
        t.hp=percent(own.hp,30+api.draw(0,110))
        local damage=40+api.draw(0,120)
        t.low,t.high=percent(own.low,damage),percent(own.high,damage)
        t.speed=math.max(4,percent(own.speed,30+api.draw(0,60))+1)
    else
        -- Lines 5030-5072: henchmen add a part of the other one's numbers.
        t.attack+=percent(own.attack,30+api.draw(0,70))
        t.defense+=percent(own.defense,30+api.draw(0,70))
        t.hp+=percent(own.hp,40+api.draw(0,80))
        t.low+=percent(own.low,50+api.draw(0,80))
        t.high+=percent(own.high,50+api.draw(0,100))
        t.speed+=1
    end
end

-- Lines 3331-3396.
local function trophy(e:api.ChallengePrize,r:api.ChallengePrizeResult)
    local who={["Z-10"]=e.name}
    local pick=api.draw(0,4)
    if e.lost then return end
    if pick<=1 then
        local base=e.level//5+1
        r.resource=api.draw(0,6)
        r.count=if r.resource<6 then api.draw(1,4)+base else base*750+1000+api.draw(0,1500)
        r.text=say("Diff_Mod.A glorius victory",who)
    elseif pick==2 then
        r.primary=api.draw(0,3)
        r.text=say("Diff_Mod.A glorius victory",who)
    else
        local xp=math.min(15000000,e.experience)
        r.experience=(xp*120//100-xp)//100*15+3000
        r.text=say("Diff_Mod.A glorius victory2",who)
    end
end

-- Lines 3408-3498.
local function prize(e:api.ChallengePrize,r:api.ChallengePrizeResult)
    r.primary,r.resource=-1,-1
    if e.commander then
        trophy(e,r)
        return
    end
    local c=e.options
    if not has(conf.guards(c),4096) then return end
    local chance=if c.reward>=0 then c.reward else conf.reward(c)
    if api.draw(0,100)>chance or e.lost then return end
    local level=e.level
    local kind=api.draw(0,6)
    if chance>=60 then kind=api.draw(0,7) end
    if chance>=75 then kind=api.draw(0,8) end
    local coin=api.draw(0,2)
    if kind>=7 and coin==1 then return end
    local who={["Z-10"]=e.name}
    if kind<=2 then
        local base=level//8+1+(if chance>=100 then 3 else 0)+(if chance>=120 then 2 else 0)
        r.resource=api.draw(0,6)
        r.count=if r.resource<6 then api.draw(0,2)+base else base*500+100+api.draw(0,1000)
        r.text=say("Diff_Mod.Battle Reward1",who)
    elseif kind==3 then
        r.primary=api.draw(0,3)
        r.text=say("Diff_Mod.Battle Reward2",who)
    elseif kind<7 then
        local xp=level*300
        if level>=30 then xp*=2 end
        if level>=40 then xp*=2 end
        if level>=50 then xp*=4 end
        if chance>=100 then xp=xp*125//100 end
        if chance>=120 then xp=xp*120//100 end
        r.experience=math.min(15000000,xp)
        r.text=say("Diff_Mod.Battle Reward3",who)
    elseif kind==7 then
        -- The game draws the spell. It is lost on a hero without the Wisdom.
        r.spell=e.book
        r.text=say("Diff_Mod.Battle Reward4",who)
    else
        r.artifact=if api.draw(0,2)==2 then 4 else 2
        r.text=say("Diff_Mod.Battle Reward5",who)
    end
end

return {visitor=visitor,stats=stats,talent=talent,buffs=buffs,officer=officer,prize=prize}
