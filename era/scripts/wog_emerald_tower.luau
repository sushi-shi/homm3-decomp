--!strict
-- WoG 44. The release resets the tower on the first day of a month.
local api = require("./api")
local m = require("./ids").creature
local names = require("./visits").unit
local prefixes = {
    "Mean","Mighty","Fierce","Aggressive",
    "Thick-skinned","Steadfast","Toughened","Armoured",
    "Sharp and Pointy","Powerful","Dangerous","Annihilating",
    "Bulky","Sturdy","Reinforced","Healthy",
    "Speedy","Fast","Quick","Rapid",
    "Fertile","Prolific","Promiscuous","Multiplying",
    "Loaded","Well-stocked","Energized","Archer",
    "Enchanted","Magical","Mystical","Divine",
    "Floating","Flying","Levitating","Gliding",
    "Garlic Breath","Bad Breath","Dragon Breath","Long-Reaching",
    "Dead","Undead","Soulless","Spectral",
    "Living","Vital","Zest","Dynamic",
    "Unflappable","Stoic","Unfeeling","Unemotional",
    "Energetic","Furious","Frenzied","Combative",
    "Whirlwind","Deadly","Ferocious","Circular",
    "Vicious","Overwhelming","Savage","Unstoppable",
    "Stubborn","Strong-willed","Strong-minded","Intelligent",
    "Soggy","Non-Combustible","Fire Resistant","Watery",
    "Fist Fighting","Brawling","Sparring","Combat Trained",
}
local effects={"Attack","Defense","Damage","Health","Speed","Growth","24 shots","Spell charges",
    "Flight","Breath attack","Undead","Living","No morale","Two attacks","Strike all adjacent",
    "No retaliation","Mind immunity","Fire immunity","No melee penalty"}
local costs={15,30,25,25,20,75,1000,0,15,15,10,10,5,25,30,20,10,10,10}
local currency={3,2,5,4,1,0,6}
local resources={"Wood","Mercury","Ore","Sulfur","Crystal","Gems","Gold","Mithril"}

local function register(e: api.Landmark,r: api.LandmarkResult)
    if e.id==65 then r.name,r.hint="Emerald Tower","Improve a creature type permanently." end
end

local function title(e: api.SpeciesTitle,r: api.SpeciesTitleResult)
    r.prefix=prefixes[e.id]
    local powers: {string}={}
    for i=0,10 do if e.acquired[i] then table.insert(powers,effects[i+9]) end end
    r.details=table.concat(powers,", ")
end

local function available(e: api.EmeraldTower): {number}
    local slots: {number}={}
    local seen: {[number]: boolean}={}
    for i=0,6 do
        local s=e.species[i]
        if s.unit<0 or s.count<=0 or s.weekly or seen[s.unit] then continue end
        if s.times==0 and e.total>=12 or s.times>=10000 then continue end
        if s.unit>=m.emissaryOfWar and s.unit<=m.emissaryOfLore then continue end
        seen[s.unit]=true
        table.insert(slots,i)
    end
    table.sort(slots,function(a,b) return e.species[a].unit<e.species[b].unit end)
    return slots
end

local function special(s: api.Species, ability: number): boolean
    if s.hits[ability-1] then return false end
    local id=s.unit
    if ability==1 then return id~=m.devil and id~=m.archDevil and id~=m.hellBaron end
    if ability==2 then return not s.hits[6] end
    if ability==3 or ability==4 then return not s.acquired[2] and not s.acquired[3] end
    if ability==7 then return not s.hits[1] and id~=m.vampireLord and id~=m.ghost and id~=m.bloodDragon end
    if ability==11 then return s.shooter end
    return true
end

local function increments(s: api.Species,r: api.EmeraldTowerResult)
    if s.times>0 then
        for i=0,4 do r.steps[i]=s.steps[i] end
    else
        r.steps[0]=math.max(1,s.damage//5)
        r.steps[1]=math.max(1,s.hp//5)
        r.steps[2]=math.max(1,s.speed//4)
        r.steps[3]=math.max(1,s.growth//2)
        if s.charges>0 and s.charges<=12 then
            local base=math.clamp(s.level-2,1,4)*5
            r.steps[4]=math.clamp(base+1-s.charges,math.max(2,base-5),base)
        end
    end
end

local function offer(e: api.EmeraldTower, r: api.EmeraldTowerResult,slot: number,option: number)
    local s=e.species[slot]
    increments(s,r)
    local group,total=0,0
    for i=0,6 do
        local other=e.species[i]
        if other.unit==s.unit then group+=other.count end
        total+=other.count
    end
    local function leave(message: string)
        for i=0,7 do r.price[i]=0 end
        r.price[5],r.action,r.prompt=1,"deposit",message.." The wizard keeps one gem."
    end
    if e.human then
        if e.phase>=1000 and e.choice~=0 then leave("You decline."); return end
        local take=math.max(1,s.growth+math.max(1,s.growth//2))
        if group<take or total<=take then leave("Too few troops for this sacrifice."); return end
        r.sacrifice=take
        for i=0,5 do r.price[i]=s.times*(if i==0 or i==2 then 20 else 10) end
        r.price[5]+=if option==7 and s.shots>=12 then 1 else 7
        r.price[currency[option] or 7]+=if option==8 then r.steps[4] else costs[option]
        local due: {string}={}
        for i=0,7 do
            if r.price[i]>e.funds[i] then leave("Not enough "..resources[i+1].."."); return end
            if r.price[i]>0 then table.insert(due,tostring(r.price[i]).." "..resources[i+1]) end
        end
        if e.phase<1000 then
            r.action,r.phase="menu",1000+slot*100+option
            r.prompt=string.format("%s for %s? Leave %d creatures and pay %s, including admission.",
                effects[option],names[s.unit] or "this species",take,table.concat(due,", "))
            r.choices[0],r.choices[1]="Accept","Decline"
            return
        end
    end
    r.slot,r.action=slot,"enhance"
    if option==1 then r.attack=5
    elseif option==2 then r.defense=5
    elseif option==3 then r.damage=math.min(1000,r.steps[0])
    elseif option==4 then r.hp=r.steps[1]
    elseif option==5 then r.speed=r.steps[2]
    elseif option==6 then r.growth=r.steps[3]
    elseif option==7 then r.shots=24-s.shots
    elseif option==8 then r.charges=1
    else r.ability=option-8 end
    local gain=if option==9 or option==10 or option>=14 and option<=16 then 10 else 5
    r.value=math.min(2147483647-s.value,s.value*gain//100)
    r.title=(option-1)*4+1+e.roll[2]%4
    r.prompt=(names[s.unit] or "Creatures").." gain "..effects[option].."."
end

local function options(e: api.EmeraldTower,slot: number,r: api.EmeraldTowerResult): {number}
    local s=e.species[slot]
    local valid={1,2,3,4,5}
    if s.unit~=m.ghost then table.insert(valid,6) end
    if e.human and s.shots>0 and s.shots<24 and s.unit~=14 and s.unit~=15 then table.insert(valid,7) end
    if e.mithril then
        increments(s,r)
        if e.human and r.steps[4]>0 then table.insert(valid,8) end
        for i=1,11 do if special(s,i) then table.insert(valid,i+8) end end
    end
    return valid
end

local function best(e: api.EmeraldTower, slots: {number}): number
    local score,slot=-1,slots[1]
    for _,i in slots do
        local s=e.species[i]
        local value=0
        for j=0,6 do
            if e.species[j].unit==s.unit then value+=s.value*e.species[j].count end
        end
        if value>score then score,slot=value,i end
    end
    return slot
end

local function visit(e: api.EmeraldTower,r: api.EmeraldTowerResult)
    if e.used>0 and (e.used-1)//28==(e.day-1)//28 then
        r.prompt="The wizard is busy until next month."; return
    end
    local slots=available(e)
    if #slots==0 then r.prompt="No creature can be improved."; return end
    if not e.human then
        local slot=best(e,slots)
        local valid=options(e,slot,r)
        local powers: {number}={}
        for _,id in valid do if id>8 then table.insert(powers,id) end end
        local option=1+e.roll[0]%(if #powers>0 then 9 else 6)
        if #powers>0 and (option>6 or option==6 and e.species[slot].unit==m.ghost) then
            option=powers[1+e.roll[1]%#powers]
        end
        if table.find(valid,option) then offer(e,r,slot,option) end
        return
    end
    if e.phase==0 then
        if e.funds[5]<7 then r.prompt="Admission requires seven gems."; return end
        r.action,r.phase="menu",1
        r.prompt="Consult the wizard for seven gems? Six are refunded if you decline."
        r.choices[0],r.choices[1]="Enter","Leave"
        return
    elseif e.phase==1 then
        if e.choice~=0 then return end
        r.action,r.phase,r.prompt="menu",2,"Choose a species."
        for i,slot in slots do r.choices[i-1]=names[e.species[slot].unit] or "Creature" end
        return
    end
    if e.choice<0 then r.action,r.price[5]="deposit",1; return end
    if e.phase>=1000 then
        offer(e,r,(e.phase-1000)//100,e.phase%100)
        return
    end
    local slot=if e.phase==2 then slots[e.choice+1] else (e.phase-100)//10
    local valid=options(e,slot,r)
    local page=if e.phase==2 then 0 else e.phase%10
    if e.phase~=2 and e.choice<7 then
        offer(e,r,slot,valid[page*7+e.choice+1]); return
    end
    if e.phase~=2 then page+=1 end
    r.prompt,r.action,r.phase="Choose an improvement.","menu",100+slot*10+page
    for i=0,6 do
        local option=valid[page*7+i+1]
        if not option then break end
        r.choices[i]=effects[option]
    end
    if (page+1)*7<#valid then r.choices[7]="More..." end
end

return {onLandmark=register,onEmeraldTower=visit,onSpeciesTitle=title}
