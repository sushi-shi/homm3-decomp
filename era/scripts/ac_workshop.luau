--!strict
--@library
local api = require("./api")
local upgrades = require("./ac_workshop_data")
local skills = require("./ac_data").skills
local relics = require("./ac_relics")
local machines={"Ballista","Ammo Cart","First Aid Tent","All machines"}
local resources={"Wood","Mercury","Ore","Sulfur","Crystal","Gems","Gold"}
local ranks={"Basic","Advanced","Expert","Master","Grandmaster"}

local function shots(h: api.Adventurer,plan: api.Engineering): (number, number)
    local ss,id=h.career.skills,h.hero
    local rate=100+5*ss[10]+plan.maintained+plan.resisted+relics.efficiency(h)
    for i=0,23 do
        local n=plan.levels[i]
        if n>0 then rate+=upgrades[i].levels[n].efficiency end
    end
    if plan.levels[9]==3 then rate+=5*(ss[10]+ss[20]+ss[27]) end
    for _,item in {45,42,61,65} do if h.worn[item] then rate+=10 end end
    local count=1+math.max(0,ss[20]-2)+plan.levels[1]
    if h.worn[142] then
        rate+=15
        count+=1
    end
    if id==6 or id==97 or id==54 then count+=1+math.clamp(h.level//20,0,5) end
    if id==81 then
        rate+=14+h.level
        local base=rate-5*count
        for _,limit in {195,295,395} do if base>=limit then count+=1 end end
    end
    return count,math.clamp(rate-5*count,1,2000)
end

local function trade(e: api.Improvement,r: api.ImprovementResult)
    local h,page=e.leader,e.page%4
    local ss=h.career.skills
    local known,ultimate=0,-1
    for i=0,27 do if ss[i]>0 then known+=1 end end
    for i=0,23 do
        r.levels[i]=e.plan.levels[i]
        if i//12==e.page//4 and r.levels[i]==3 then ultimate=i end
    end
    if e.levelUp then
        if h.human then
            local honor=relics.count(h.worn,relics.sets.honor)
            if honor<2 then return end
            if e.roll[0]%101<(if honor==4 then 50 else 20) then
                local id=1+e.roll[1]%23
                local old=r.levels[id]
                if old==0 or (old==1 and e.roll[2]%2==1) then
                    r.levels[id]+=1
                    r.prompt="The Champion's Honor grants "..upgrades[id].name.." "..r.levels[id].."."
                end
            end
            if honor>=3 and e.roll[3]%101<=25 then
                r.primary=1+e.roll[4]%4
                r.prompt..="\nThe Champion's Honor increases "..({"Attack","Defense","Power","Knowledge"})[r.primary].."."
            end
        elseif h.level>5 and h.level<=50 then
            for index=0,h.level-1 do
                local id=(e.roll[index]%24+12)%24
                local req=upgrades[id].levels[1].requirements[1]
                if r.levels[id]==0 and (not req or ss[req[1]]>0) then
                    r.levels[id]=1
                    break
                end
            end
        end
        return
    end
    local count,efficiency=shots(h,e.plan)
    r.title=string.format("{%s}   %s\nEfficiency %d%%   Ballista shots %d",
        if e.page>=4 then "Enchantments" else "Upgrades",machines[page+1],efficiency,count)
    for i=0,2 do
        local id=3*e.page+i
        local rule=upgrades[id]
        local level=r.levels[id]
        local nextLevel=math.min(3,level+1)
        local offer=rule.levels[nextLevel]
        r.name[i]=string.format("%s   %d/3",rule.name,level)
        r.help[i]=rule.levels[math.max(1,level)].effect
        if e.choice~=i then continue end
        local cost: {string}={}
        local requirements: {string}={}
        local status=""
        if level>=3 then status="Already at the highest level."
        elseif page<3 and not e.present[page] then status="Equip the "..machines[page+1].." first."
        elseif page==3 and not (e.present[0] or e.present[1] or e.present[2]) then status="Equip a war machine first."
        elseif nextLevel==3 and ultimate>=0 then status="You already have an ultimate improvement from this master."
        elseif nextLevel==3 and known>10 then status="An ultimate improvement requires ten secondary skills or fewer." end
        for _,req in offer.requirements do
            local skill,need=req[1],req[2]
            table.insert(requirements,ranks[need].." "..skills[skill][1])
            if status=="" and ss[skill]<need then status="Required skills missing." end
        end
        for j,amount in offer.price do
            if amount>0 then
                table.insert(cost,amount.." "..resources[j])
                if status=="" and amount>e.funds[j-1] then status="Insufficient resources." end
            end
        end
        local query=if status=="" then "Purchase?" else status
        r.prompt=string.sub(string.format("{%s %d}\n%s\n%s\n%s\n%s",rule.name,nextLevel,
            string.sub(offer.effect,1,400),table.concat(requirements,", "),table.concat(cost,", "),query),1,714)
        if status=="" then
            r.buy=true
            r.levels[id]=nextLevel
            for j,amount in offer.price do r.cost[j-1]=amount end
        end
    end
end

local function number(row: {number}, n: number): number
    return row[n] or 0
end

local function train(e: api.BattleTraining,r: api.BattleTrainingResult): number
    local h,v,b=e.leader,e.plan.levels,r.machines
    local count,eff=shots(h,e.plan)
    b.efficiency,r.shots=eff,count
    local all=v[9]
    b.defense=number({5,10,20},all)
    b.fortified=number({250,500,1000},all)
    if v[11]>=2 then
        b.fortified+=400
        b.defense+=10
        b.attack=10
    end
    if v[21]==1 then b.shield[e.roll[6]%3]=true end
    if v[21]>=2 then b.shield[0],b.shield[1]=true,true end
    if v[21]==3 then b.shield[2],b.protectArmy=true,true end
    b.immunity=number({50,100,100},v[22])
    b.gains=v[22]==3
    b.aura=number({10,15,20},v[23])
    b.auraBonus=v[23]==3
    if h.worn[5] then
        b.mana=math.min(1000,eff//20+number({5,10,25},v[16]))
        b.supply=v[3]*100
        b.firstSpeed=number({1,1,2},v[3])
        b.shooter=v[5]
        b.burn=number({10,15,30},v[17])
        r.movement=math.min(20,r.movement+b.firstSpeed)
        r.ranged+=b.shooter
    end
    if h.worn[6] then
        b.life=5*v[20]
        r.health+=b.life
    end
    b.healing=number({25,50,50},v[6])
    b.doubleTent=v[6]==3
    b.reserve=number({300,600,1000},v[7])
    b.recovery=number({10,15,25},v[7])
    b.extraTurn=v[0]==3
    b.morale=number({10,20,20},v[0])
    return eff
end

local function care(e: api.EquipmentCare,r: api.EquipmentCareResult)
    local v,h,roll=e.plan.levels,e.leader,e.roll
    if not e.won then return end
    if v[10]>0 then
        r.restore=bit32.band(e.lost,7)
        for i=0,2 do
            if bit32.extract(r.restore,i)~=0 then
                if v[10]==1 then r.cost+=300 elseif v[10]==3 then r.improved+=2 end
            end
        end
    end
    local cart=h.worn[5] or bit32.btest(r.restore,2)
    if e.attack and (cart or h.worn[19]) then
        local _,eff=shots(h,e.plan)
        local bonus=number({5,10,30},v[16])+(if v[3]==3 then 20 else 0)
        r.mana=math.clamp(eff//20-5+bonus+(if cart then 3 else 0)+(if h.worn[19] then 5 else 0),0,1000)
        r.overflow=v[16]==3
    end
    local grade=v[4]
    local pick=roll[0]%100
    if grade==0 or not e.attack or not h.human or pick>number({15,20,35},grade) then return end
    local late=e.day>170
    local extra=number({0,2,5},grade)
    if pick<=3 then
        r.goods[6]=math.clamp((1+roll[1]%(1+math.max(0,h.level)))*300+200+roll[2]%5001
            +1000*extra+(if late then 2000 else 0),1,1000000)
        r.text="Goblin Support recovered "..r.goods[6].." gold."
    elseif pick<=7 then
        local resource=roll[2]%6
        local n=1+roll[1]%13+extra+(if late then 2 else 0)
        r.goods[resource]=if resource==0 or resource==2 then n*3//2 else n
        r.text="Goblin Support found "..r.goods[resource].." "..resources[resource+1].."."
    elseif pick<=10 then
        local slot=roll[3]%7
        r.unit=e.troops[slot].unit
        if r.unit<0 or grade==3 then r.unit=(h.profession//2)*14+roll[4]%14 end
        if e.day<16 and r.unit%14>=12 then r.unit=137 end
        if e.day<8 and r.unit%14>=10 then r.unit=138 end
        r.count=math.max(1,7-(r.unit%14)//2)+roll[5]%3
        r.text="Goblin Support found new volunteers."
    elseif pick<=13 then
        r.experience=math.clamp((150*h.level+roll[1]%1001+(if late then roll[2]%2001 else 0)
            +number({0,10000,20000},grade))*(if h.level>15 then 2 else 1),0,1000000)
        r.text="Goblin Support found a scroll worth "..r.experience.." experience."
    elseif pick==14 then
        r.artifact=7+roll[1]%124
        r.text="Goblin Support found an artifact."
    else
        local index=roll[2]%7
        if index==6 then r.goods[6]=500+roll[3]%4501 else r.goods[index]=2+roll[3]%10 end
        r.text="Goblin Support recovered additional supplies."
    end
end

local cripple={{50,25,10},{75,30,15},{100,35,20}}
local losses={{20,1},{50,2},{75,3},{100,4},{200,5},{400,10},{600,15},{1000,25},{100000,100},{1000000,1000}}
local function impact(e: api.MachineImpact,r: api.MachineImpactResult)
    local v=e.plan.levels
    if not e.attacker then
        local n=v[15]
        if n>0 and (n==3 or e.type==148) and e.damage>=e.hp then
            r.shock=math.min(2147483647,(e.enemyHP//4+number({2000,2500,3500},n))*(100-5*e.resistance)//100)
        end
        return
    end
    if not e.shooting then return end
    local burn=number({10,15,30},v[17])
    if burn>0 then r.burn=e.damage*burn//100 end
    if e.type~=146 then return end
    if v[2]>0 and e.roll[0]<cripple[v[2]][math.min(3,1+e.hits)] then
        r.weaken,r.slow=4,1
        if v[2]==3 then
            for _,band in losses do
                if e.unitHP<=band[1] then
                    r.health=band[2]
                    break
                end
            end
        end
    end
    if v[12]>0 then r.blast=math.min(1000000,e.damage//number({5,3,2},v[12])) end
    if v[13]>0 then r.extra=math.max(0,number({20,30,50},v[13])+e.power*v[13]*5) end
    if v[14]>0 and e.roll[1]<=number({15,20,50},v[14]) then
        local strength=math.max(1,e.power//number({4,2,1},v[14]))
        r.spell=15+(e.roll[2]%7)//2
        r.extra=math.min(2147483647,r.extra+strength*number({20,30,50,80},r.spell-14))
    end
end

local revived={{6,5,4,3,2,1,1},{10,7,6,5,3,2,2},{20,10,10,8,5,4,3}}
local function treat(e: api.Treatment,r: api.TreatmentResult)
    local v=e.plan.levels
    if e.amount<=0 then return end
    r.reward=math.min(1000000,e.amount*number({1,3,5},v[8]))
    if v[8]==3 and e.rolls[0]<50 then r.improve=({0,0,1,1,2,3,4})[1+e.rolls[1]%7] end
    local n=v[19]
    if n==0 or e.tier<0 or e.tier>6 or e.total>=e.limit then return end
    local chance=number({80,75,70,65,63,58,35},e.tier+1)+number({0,10,25},n)
    if e.rolls[2]<chance then r.extra=revived[n][e.tier+1] end
end

local function travel(e: api.MachineTravel,r: api.MachineTravelResult)
    r.movement=100*e.supply
end
local addButton=require("./gem_functions").button
local function townMenu(e:api.TownMenu,r:api.TownMenuResult)
    local visitor=e.city.visiting
    if visitor<0 then return end
    addButton(r,"ac.equipment","Blacksmith","Improve this hero's war machines.",visitor,0)
    addButton(r,"ac.equipment","Enchantment","Enchant the visiting hero's war machines.",visitor,1)
    addButton(r,"ac.time","Time Market","Spend gold and time to reduce a secondary skill.",visitor)
end
local function townCommand(e:api.TownCommand,r:api.TownCommandResult)
    if e.city.visiting<0 or e.parameters[0]~=e.city.visiting then return end
    if e.key=="ac.equipment" then r.action=if e.parameters[1]==1 then "enchant" else "workshop"
    elseif e.key=="ac.time" then r.action="timeMarket" end
end
return {shots=shots,townMenu=townMenu,townCommand=townCommand,trade=trade,train=train,care=care,impact=impact,treat=treat,travel=travel}
