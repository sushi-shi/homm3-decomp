--!strict
--@library
local api = require("./api")
local ranged = require("./ac_officers").ranged
local spells = {37,27,17,21,39,15,43,53,69}

local function passive(o: api.Officer, id: number): boolean
    return o.faction==id or (o.path==25 and o.second==id)
end

local function mastery(o: api.Officer,id: number): boolean
    return (o.path==id and o.master) or (o.path==29 and o.inherited==id)
end

local function scale(n: number,pct: number,limit: number): number
    return math.clamp(n*pct//100,1,limit)
end

local function training(e: api.OfficerTraining,r: api.OfficerTrainingResult,flags: number)
    local s,h,o=r.stats,e.leader,e.officer
    local v,p,l=o.traits,o.path,o.level
    local attack,defense=h.primary[0],h.primary[1]
    if o.faction==7 then
        s.attack=math.max(0,s.attack-attack//2)
        s.defense=math.max(0,s.defense-defense//2)
    end
    local share=if bit32.btest(flags,128) then 25 else 100
    if passive(o,7) then share+=25*v[6]//100 end
    -- The host adds the hero's primary stats when it places the Commander.
    s.attack=math.clamp((s.attack+attack*share//100)*v[0]//100-attack,0,1000)
    s.defense=math.clamp((s.defense+defense*share//100)*v[1]//100-defense,0,1000)
    s.low,s.high=scale(s.low,v[2],1000000),scale(s.high,v[2],1000000)
    s.hp=scale(s.hp,v[3],1000000)
    s.speed=math.min(99,scale(s.speed,v[4],99)+e.speed)
    s.resistance=math.min(100,s.resistance+e.resistance)
    if h.hero==4 then r.regenerate=math.clamp(5+h.level//2,0,100) end
    s.spell=if o.spell>=0 then o.spell else spells[o.faction+1]
    s.casts=math.max(0,s.casts-1)
    if p==4 or p==14 or p==24 then s.casts+=1 end
    if s.spell==69 then s.casts=math.min(1,s.casts) end
    s.power=scale(s.power,v[5],10000)
    s.ranged=p~=9 and (s.ranged or ranged(p))
    r.shots=if p==12 then 1 elseif s.ranged then 24 else 0
    if p==12 or p==9 then s.twice=false end
    r.closeShot=mastery(o,12)
    if p==8 or p==18 or p==19 or p==28 then s.undead=true end
    if mastery(o,7) or mastery(o,27) or p==17 then r.attacks=if mastery(o,17) then 2 else 1 end
    if mastery(o,16) then s.twice=true end
    r.slayer=p==11
    r.bless,r.prayer=mastery(o,21),mastery(o,21)
    if mastery(o,4) then r.critical=15 elseif mastery(o,14) then r.critical=10 end
    if mastery(o,5) then r.magic=10 elseif mastery(o,24) then r.magic=15 end
    if passive(o,1) then
        r.tentHP,r.tentHeal,r.tentPool=15*l*v[6]//100,5*l*v[6]//100,30*l*v[6]//100
    end
    if passive(o,6) then
        r.ballistaHP,r.ballistaDamage=15*l*v[6]//100,(l//9+1)*v[6]//100
    end
    if passive(o,8) then r.pacifist=math.clamp(1+h.level//5+v[6]//20,0,80) end
    if p==6 or p==16 or p==26 or mastery(o,6) then
        r.radius=if mastery(o,6) then 3 else 2
        r.auraAttack=math.min(1000,4*v[7]//100)
        r.auraDefense,r.auraSpeed=r.auraAttack,math.min(50,2*v[7]//100)
        if p==26 then r.fear=math.min(100,o.kills//10+20) end
    end
    if mastery(o,15) then r.machine=math.min(1000,o.kills) end
    r.hostile=s.spell>=15 and s.spell<=26
    s.title=if p==0 then s.title else e.title
    s.description=string.format("{%s   Level %d}\nExperience %d   Stacks defeated %d/%d%s\nAttack %d   Defense %d   Health %d\nDamage %d-%d   Speed %d\nSpell %d%%   Passive %d%%   Aura %d%%   Resistance %d%%",
        s.title,l,e.npc.experience,o.kills,e.cap,if o.master then "   Master" else "",
        s.attack+attack,s.defense+defense,s.hp,s.low,s.high,s.speed,v[5],v[6],v[7],s.resistance)
end

local function strike(e: api.OfficerStrike,r: api.OfficerStrikeResult)
    local o=e.officer
    local k,p,l,v=o.kills,o.path,o.level,o.traits[6]
    local dmg=math.min(e.damage,e.before)
    local chance=e.rolls
    local kills=math.max(0,(e.before+math.max(1,e.health)-1)//math.max(1,e.health)
        -(e.targetHP+math.max(1,e.health)-1)//math.max(1,e.health))
    r.kill=e.kill or (p==9 and chance[0]<33)
    if passive(o,0) then
        r.experience=math.min(1000000,(if e.shooting then dmg//2 else dmg)*(200+5*l)*v//10000)
    end
    if passive(o,2) then
        r.mana=math.min(1000,(if l<20 then 2 elseif l<35 then 3 elseif l<50 then 4 else 6)*v//100)
    end
    if passive(o,3) then r.charm=e.living and e.targetHP>0 and e.targetHP<=(l*75+e.hp)*v//100 end
    if passive(o,4) and e.living then
        r.skeletons=math.min(1000000,kills*20*v//(if e.shooting then 20000 else 10000))
    end
    if passive(o,5) then
        local gold=dmg*80//100
        if e.adjacent then gold=gold*80//100 end
        r.gold=math.min(1000000,gold*v//100)
    end
    if (passive(o,7) and chance[1]<v//2) or (mastery(o,3) and chance[1]<50) then
        r.weaken=1+l//10
        r.slow=1+l//25
    end
    local bonus=0
    if p==11 and (e.tier>=6 or e.dragon) or p==21 and (e.undead or not e.living) then bonus+=2*k+10 end
    if p==13 and e.counter then bonus+=5+k end
    if p==27 then bonus+=e.distance*math.min(5,k//50+1) end
    if (mastery(o,1) and not e.shooting or mastery(o,2) and e.shooting) and chance[2]<33
        or (p==11 or p==21) and chance[2]<25 or mastery(o,13) and e.counter and chance[2]<50 then bonus+=100 end
    if o.hero==105 and not e.shooting then
        r.surround=math.clamp(e.damage*(73+o.experienceLevel*2)//100,0,2147483647)
    end
    local extra=e.damage*bonus//100
    if p==12 and e.shooting then extra+=e.before*math.min(50,k//7+7)//100 end
    if p==19 and not e.shooting and e.living then r.drain=math.min(1000000,dmg//4) end
    if p==22 and e.shooting then r.arrows=math.min(16,k//50+(if o.master then 1 else 0)) end
    if p==18 and e.shooting then r.blast=math.min(2147483647,dmg*(k+10)//100) end
    if p==9 or mastery(o,9) then
        local fire=(20+l+o.magic*l)*o.traits[5]//100
        extra+=fire
        r.blast=if mastery(o,9) then fire else fire//2
    end
    if (p==7 or p==17) and chance[3]<(if p==17 then 50 else 25) then
        local resource=chance[4]%7
        local gain=if resource==6 then 100+10*l else 1+chance[5]%3
        r.goods[resource]=math.min(1000000,gain*(if p==7 then 100 else 100+k+(if o.master then 100 else 0))//100)
    end
    if p==28 and e.kill and e.living then
        local tier=math.clamp(e.tier,0,5)
        r.raised=56+2*tier+(if o.master then 1 else 0)
        r.count=math.clamp(kills*(10+k)//100,1,1000000)
    end
    r.attackerBonus=mastery(o,26) and e.kill and e.other
    r.extra=math.min(2147483647,extra)
end

local function defense(e: api.OfficerDefense,r: api.OfficerDefenseResult)
    local o=e.officer
    local n=e.damage
    if o.hero==36 and e.roll<math.clamp(30+o.experienceLevel//2,30,100) then
        n=n*(100-math.clamp(50+o.experienceLevel//2,50,95))//100
    end
    if o.path==7 then
        local speed=e.speed
        local chance=if speed>=100 then 75 elseif speed>80 then 60 elseif speed>65 then 55 else math.min(50,speed)
        if e.roll<chance then n=0 end
    end
    if mastery(o,11) and e.tier>=6 then n=n//2 end
    if o.path==23 and e.surround then n=n*math.max(0,95-o.kills//4)//100 end
    if n>=e.hp and e.hp>0 and not e.spent then
        if mastery(o,8) then
            n=math.max(0,e.hp-math.max(1,e.capacity//4))
            r.spent=true
        elseif mastery(o,23) then
            n=e.hp-1
            r.spent=true
        end
    end
    r.damage=n
end

local offense: {[number]: {number}} = {
    [15]={75,1},[16]={90,2},[17]={100,3},[18]={140,15},[19]={75,12},[20]={70,5},
    [21]={50,5},[22]={70,7},[23]={75,7},[24]={60,9},[25]={60,9},[26]={100,15},
}
local function spell(e: api.OfficerSpell,r: api.OfficerSpellResult)
    local o,id=e.officer,e.casting
    local l,m,v=o.level,o.magic,o.traits[5]
    r.power=e.power
    local raw=offense[id]
    if raw then
        local damage=(({20,20,30,60,100,200})[m+1]+math.min(l,50))*(100+10*e.sorcery)//100
        damage=damage*math.max(1,e.points+v+l)//100
        damage=damage*raw[1]//100
        local cost=m+raw[2]
        if e.mana<cost then damage=damage//2 else r.mana=cost end
        local crit=e.critical+(if mastery(o,4) then 15 elseif mastery(o,14) then 10 else 0)
        if e.roll<crit then damage=damage*math.max(100,e.criticalDamage)//100 end
        r.quantity=math.clamp(damage,1,1000000)
    elseif id==37 and e.tier>=0 and e.tier<=6 then
        local chance=({85,82,80,78,75,65,45})[e.tier+1]+(v-100)//4
        if e.roll<=chance then r.resurrect=7-e.tier end
    elseif id==39 then
        r.quantity=math.min(1000000,({85,100,150,200,250,350})[m+1]*v//100)
    elseif id==27 then r.block=math.min(1000000,(50+2*l*m)*v//100)
    elseif id==43 then r.bloodlust=math.min(1000000,(50+3*l*m)*v//100)
    elseif id==53 then r.haste=math.min(1000,v//30)
    elseif id==69 then
        local factor=if l>=55 then 25 elseif l>=50 then 20 elseif l>=30 then 10 else 5
        local hp=(30+factor*l)*m*v//100
        if e.hero==88 or e.hero==129 then hp=hp*(122+3*l)//100 end
        r.summonedHP=math.clamp(hp,1,1000000)
        r.summonedDamage=math.clamp((2+l)*m*v//150,1,1000000)
    end
end

local caster={11,13,15,16,17,18,19,20,21,22,23,24,25,26}
local warden={27,28,29,35,38,39,48,53,54,59,60,62,65,66}
local prices={5000,8000,10000,15000,20000}
local required={5,10,20,30,50}

local function study(e: api.OfficerStudy,r: api.OfficerStudyResult)
    if e.path~=14 and e.path~=24 then return end
    local school=if e.path==14 then caster else warden
    local initial=spells[e.faction+1]
    r.spells[0]=initial
    local slot=0
    for _,id in school do
        if id==initial then continue end
        slot+=1
        r.spells[slot]=id
        if not e.owned[id] then
            local level=math.max(1,e.levels[id])
            r.price[slot],r.required[slot]=prices[level],required[level]
        end
    end
    if e.choice<0 or e.choice>slot then return end
    if e.kills<r.required[e.choice] then r.message="Defeat more stacks to learn this spell."
    elseif e.gold<r.price[e.choice] then r.message="You do not have enough gold."
    else r.selected,r.cost=r.spells[e.choice],r.price[e.choice] end
end

return {study=study,training=training,strike=strike,defense=defense,spell=spell}
