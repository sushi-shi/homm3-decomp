--!strict
--@library
local api=require("./api")
local mastery=require("./ac_mastery")
local weeks=require("./ac_weeks")
local growth=require("./ac_growth")
local combat=require("./ac_combat")
local sets=require("./ac_relics")
local data=require("./ac_magic_data")
local specialists=require("./ac_specialties")

local function spell(e:api.Spell,r:api.SpellResult)
    local row=data.spells[e.id]
    if not row then return end
    r.level,r.schools,r.power=row[1],row[2],row[7]
    for i=0,3 do r.cost[i],r.effect[i],r.value[i]=row[3+i],row[8+i],row[21+i] end
    for i=0,8 do r.probability[i]=row[12+i] end
end

local function tier(score:number,thresholds:{number}):number
    for i,n in thresholds do if score<n then return i-1 end end
    return #thresholds
end

-- Effects stored as a percentage of damage taken use the reverse sign.
local function scaling(id:number,ms:number):number
    if id>=30 and id<=33 then return -math.min(99,ms//4+7) end
    if id==36 then return math.min(100,ms//4+7) end
    if id==27 or id==28 then
        if ms>=30 then return -math.min(99,ms//5+5) end
        return -(({3,5,8})[tier(ms,{15,20,25})] or 0)
    end
    if id==54 then
        if ms>=40 then return -math.min(95,ms//5+4) end
        return -2*tier(ms,{15,20,25,30,35})
    end
    if id==29 then
        if ms>=110 then return ms*3//10-10 end
        return ({2,5,8,10,12,15,17,20})[tier(ms,{20,25,30,40,50,65,85,100})] or 0
    end
    if id>=43 and id<=47 or id==55 then return tier(ms,{25,30,35,45,55,70,90,105,130,160,200,250}) end
    if id==41 or id==42 then return tier(ms,{25,65,105,160,250}) end
    if id>=49 and id<=52 or id==58 then return tier(ms,{40,70,120,180,250}) end
    if id==53 then return if ms>=150 then ms//30 else tier(ms,{35,45,75,110}) end
    if id==48 then return if ms>=175 then ms//30 else tier(ms,{35,55,95,135}) end
    return 0
end

local function chance(h: api.Adventurer):(number,number)
    local ss,w=h.career.skills,h.worn
    local adventurer=growth.adventurer[h.hero]
    local mage=not adventurer and h.profession%2==1
    local value=h.points[1]+(if mage then 40 elseif adventurer then 25 else 10)
    local limit=if mage then 1 else 0
    if ss[18]>0 then
        value+=25
        limit+=tier(ss[18],{1,3,5})
    end
    if w[77] or w[139] then value+=15 end
    if w[76] or w[139] then limit+=1 end
    if h.career.path==3 or h.career.path==6 or (h.career.path==2 and h.career.level==5) then limit+=1 end
    if math.max(ss[14],ss[15],ss[16],ss[17])<2 then value-=25 end
    return math.clamp(value,0,100),limit
end

local function duration(h: api.Adventurer):number
    local ss,w=h.career.skills,h.worn
    local n=h.primary[2]+13
    for item,value in {[76]=5,[77]=10,[78]=15,[139]=100} do if w[item] then n+=value end end
    for i=14,17 do if ss[i]>=3 then n+=2 end end
    if ss[25]==5 then n+=10 end
    return math.clamp(n//8,1,1000)
end

local function strength(e: api.Grimoire, trainer:boolean):number
    local h=e.leader
    local n=e.strength
    if n==0 then
        n=combat.strength(h)+h.discoveries[0]
        local orbs=sets.count(h.worn,sets.sets.orbs)
        if orbs>=3 then n+=3 end
        if orbs>=4 then n+=7 end
        if sets.count(h.worn,sets.sets.basilisk)>=3 then n+=5 end
    end
    if h.career.path==2 and h.career.level==5 and e.mana>=e.capacity*95//100 then n+=15 end
    if e.week==46 then n+=20 end
    local factor=if e.area==36 then 120 elseif e.area==72 then 110 elseif e.area==144 then 85
        elseif e.area>144 then 80 else 100
    n=n*factor//100
    if trainer then n=n*75//100 end
    return math.clamp(n,1,1000)
end

local function summon(e:api.Grimoire,r:api.GrimoireResult)
    local h,w=e.leader,e.leader.worn
    local extra=if r.enabled then e.upgrade[66]*4 else 0
    for i,school in {14,17,16,15} do
        local rank=h.career.skills[school]
        local n=(r.strength*20+({100,200,300,500,750,1000})[rank+1])*({150,200,100,50})[i]//100
        if w[({81,80,82,79})[i]] then n=n*5//4 end
        if h.hero==88 or h.hero==129 then n=n*(122+3*h.level)//100 end
        n=n*(100+extra)//100
        if w[143] then n+=1000 end
        r.summoning[i-1]=math.clamp(n,1,2147483647)
        r.upgraded[i-1]=rank==5
    end
end

local factors:{[number]:number}={[27]=-1,[28]=1,[30]=-1,[54]=-1,[38]=80,[39]=100,
    [56]=5,[37]=5,[13]=35,[11]=50}
local function track(id:number):number
    if id>=30 and id<=33 then return 30 end
    if id>=66 and id<=69 then return 66 end
    return id
end

local function book(e:api.Grimoire,r:api.GrimoireResult,flags:number)
    r.cloneHealth,r.cloneReserve=2000,18
    for _,id in {28,30,44,53,58,29,31,43,55,42,52,32,41,48,49,45,27,33,46,50,54} do
        r.recast[id]=true
    end
    local h=e.leader
    r.enabled=bit32.btest(flags,1)
    r.strength=strength(e,r.enabled)
    r.chance,r.quota=chance(h)
    if bit32.btest(flags,8) then r.duration=duration(h) end
    if h.career.path==6 then
        for id=27,58 do
            local unsafe=({[35]=true,[37]=true,[38]=true,[39]=true,[40]=true,[42]=true,
                [45]=true,[47]=true,[50]=true,[52]=true,[54]=true})[id]
            r.remember[id-27]=not unsafe
        end
        r.durationLimit=2
    end
    for id=0,69 do
        local index=track(id)
        r.track[id]=index
        local ms=r.strength
        local school=data.spells[id][2]
        for j,item in {79,81,82,80} do
            if h.worn[item] and bit32.btest(school,2^(j-1)) then ms+=5 end
        end
        local effect=scaling(id,ms)+specialists.bonus(h,id)
        local bonus=if h.profession%2==1 then h.level//2 else 0
        if h.specialty>=14 and h.specialty<=17 and bit32.btest(school,({2,1,4,8})[h.specialty-13]) then
            bonus+=15
        end
        r.potency[id]=math.clamp(bonus,0,1000)
        if id==43 and sets.count(h.worn,sets.sets.battle)>=4 then effect+=2 end
        if id==48 and sets.count(h.worn,sets.sets.angels)>=5 then effect+=1 end
        if r.enabled then
            local goals=data.targets[index]
            if goals then
                r.studied[id]=true
                for _,step in goals do
                    if step>e.progress[index] then
                        r.limit[id]=step
                        break
                    end
                end
                effect+=(factors[index] or 1)*e.upgrade[index]
            elseif id>=15 and id<=26 then
                r.studied[id]=true
                -- The 2.306 script sets Damage_Spells_Increment to 1.
                r.percent[id]=e.upgrade[id]
                r.limit[id]=h.level+(if h.worn[78] or h.worn[139] then 5 else 0)
            end
        end
        r.bonus[id]=effect
    end
    summon(e,r)
    weeks.prepare(e,r)
    mastery.prepare(e,r)
end

local function lesson(e:api.SpellLesson,r:api.SpellLessonResult,flags:number)
    r.progress,r.upgrade,r.spent=e.progress,e.upgrade,e.spent
    local h,id,q=e.leader,e.spell,e.roll
    if not bit32.btest(flags,1) or not h.human or e.spent>=e.quota or q[0]%100>e.chance then return end
    local goals=data.targets[track(id)]
    if goals then
        if e.quick and q[1]%100>30 then return end
        if e.progress>=goals[#goals] then return end
        r.progress+=1
        if not table.find(goals,r.progress) then return end
        r.upgrade+=1
        r.message="Spell Trainer improved this spell to rank "..r.upgrade.."."
    elseif id>=15 and id<=26 then
        if not e.hit then return end
        if not e.slain and id~=19 and id~=24 and id~=25 and id~=26 then return end
        if id==19 and (q[1]%4~=3 or h.career.skills[15]==0) then return end
        if id==18 and e.tier<3 or (id==22 or id==23) and e.tier<1 then return end
        local limit=h.level+(if h.worn[78] or h.worn[139] then 5 else 0)
        if e.upgrade>=limit and q[2]%11<=e.upgrade-limit then return end
        r.upgrade=math.min(1000,e.upgrade+(if h.worn[139] then 2 else 1))
        r.progress=r.upgrade
        r.message="Spell Trainer increased damage to +"..r.upgrade.."%."
    else
        return
    end
    r.spent+=1
end

return {spell=spell,book=book,lesson=lesson}
