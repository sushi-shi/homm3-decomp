--!strict
--@library
local api = require("./api")
local ranks = require("./ac_rates").value
local relics = require("./ac_relics")
local explore = require("./ac_exploration")
local engineering = require("./ac_workshop")
local ids = require("./ids")
local artifact = ids.artifact

local function at(row:{number}, rank:number):number
    return row[rank] or 0
end

local function piece(h: api.Adventurer, id: number, bonus: number):number
    return if h.worn[id] then bonus else 0
end

local function strength(h: api.Adventurer):number
    local ss=h.career.skills
    local ms=h.primary[2]+piece(h,57,5)+piece(h,141,20)
    ms+=at({4,6,8,12,16},ss[25])
    for i=14,17 do ms+=at({2,3,4,6,8},ss[i]) end
    ms+=at({3,4,5,6,8},ss[18])+at({1,2,3,5,7},ss[7])
    ms+=at({1,2,3,5,7},ss[24])+at({2,3,4,5,7},ss[8])+at({0,0,0,2,3},ss[11])
    return ms
end

local function critical(h: api.Adventurer,r: api.BattleTrainingResult)
    local ss=h.career.skills
    local warrior,mage=bit32.btest(h.career.path,1),bit32.btest(h.career.path,2)
    r.critical=(if warrior then (if h.career.level==5 then 20 else 10) else 0)
        +piece(h,7,5)+piece(h,48,3)+piece(h,46,3)
    r.criticalDamage=120
    r.pierce=(if mage then (if h.career.level==5 then 25 else 15) else 0)+piece(h,141,5)+piece(h,150,10)
    r.block=at(ranks[26],ss[26])
    if h.career.path==2 then r.mageProtection=20 end
    local chance=at({0,0,0,5,10},ss[7])+at({3,4,5,7,10},ss[8])+at({6,8,10,15,20},ss[18])+ss[24]+2*ss[25]
    local dmg=125+at({0,0,0,10,20},ss[7])+at({6,8,10,15,20},ss[8])
        +at({6,8,10,15,20},ss[24])+5*(ss[18]+ss[25])
    for item,bonus in {[170]=10,[86]=5,[87]=5,[88]=5,[89]=5,[21]=4,[22]=6,[23]=8,[24]=15,[48]=3,[46]=3,[135]=15} do
        chance+=piece(h,item,bonus)
    end
    for item,bonus in {[170]=20,[27]=5,[28]=10,[29]=15,[30]=20} do dmg+=piece(h,item,bonus) end
    if h.hero==63 then chance+=h.level*2 end
    if h.specialty==7 then
        chance=(chance+h.level)*3//2
        dmg=100+(dmg-100)//2+math.max(0,chance-100)
    elseif h.specialty==18 then
        chance+=10
        dmg+=10
    end
    r.spellCrit,r.spellCritDamage=math.clamp(chance,0,100),math.clamp(dmg,0,1000)
    r.strength=strength(h)
end

local function fortune(e: api.BattleTraining,r: api.BattleTrainingResult)
    local h=e.leader
    local n=h.career.skills[9]
    if n==0 then return end
    local pick=e.roll[0]%(1+at({25,22,20,17,15},n))
    if pick>3 then return end
    local value=1+e.roll[1]%4+h.level//10
    if pick==0 then r.attack+=value
    elseif pick==1 then r.defense+=value
    elseif pick==2 then r.health+=3+e.roll[1]%5+h.level//7
    else r.speed+=1+e.roll[1]%2+h.level//20 end
    r.lucky="Luck improves "..({"attack","defense","health","speed"})[pick+1].." for this battle."
end

local spells={"Magic Arrow","Ice Bolt","Lightning Bolt","Implosion","Chain Lightning","Frost Ring","Fireball","Inferno","Meteor Shower"}
local function prophet(e: api.BattleTraining,r: api.BattleTrainingResult)
    local h=e.leader
    if h.career.path~=2 or h.career.level~=5 then return end
    local threshold=3+piece(h,73,1)+piece(h,74,2)+piece(h,138,3)
    local selected=e.roll[6]%9
    if e.roll[4]%11>threshold or not e.knownDamage[selected] then return end
    local power=10+e.roll[5]%91+piece(h,75,40)+piece(h,138,40)
    r.sets.spell[15+selected]+=power
    r.lucky..=string.format(" Arcane Prophet: %s deals %d%% more damage.",spells[1+selected],power)
end

local function training(e: api.BattleTraining,r: api.BattleTrainingResult)
    local h=e.leader
    local ss,level=h.career.skills,h.level
    local warfare=ss[19]
    r.attack=at(ranks[19],warfare)
    r.speed=at({0,1,1,2,2},warfare)
    r.minDamage=if warfare==5 then 1 else 0
    if h.specialty==19 then
        r.attack+=level//7
        if level>=10 then r.minDamage+=1 end
        if level>=20 then r.speed+=1 end
    end
    r.defense,r.maxDamage=r.attack,r.minDamage
    if ss[0]>=4 then
        local speed=1+(if h.specialty==0 then 1+level//15 else 0)
        if ss[0]==5 then r.speed+=speed else r.movement+=speed end
    end
    if ss[2]>=4 then r.movement+=1 end
    local ballistics,artillery,tent=ss[10],ss[20],ss[27]
    if e.siege then r.attack+=at({2,3,4,6,8},ballistics) end
    r.ranged=at({1,1,2,2,3},ballistics)
    r.machineLife=at(ranks[10],ballistics)
    r.ballista=at(ranks[20],artillery)
    r.health=2*tent+(if h.specialty==27 then 1+level//15 else 0)
    local efficiency=engineering.train(e,r)
    r.heal=(at(ranks[27],tent)+level*(if level>=25 then 15 else 10))*efficiency//100
    if h.specialty==27 then r.heal=r.heal*(110+level)//100 end
    r.heal=r.heal*(100+r.machines.healing)//100
    if artillery>0 and h.worn[artifact.ballista] then
        local multiplier=1+artillery+piece(h,artifact.ammoCart,1)+piece(h,artifact.speculum,1)
            +piece(h,artifact.spyglass,1)+piece(h,artifact.goldTowerArrow,1)
        -- acm_Hero_GetArtilleryMinMaxDamage uses OR. Valeska gets this
        -- bonus too, though her creature specialty is Archers.
        if e.specialtyKind==1 or e.specialtySubject==ids.creature.ballista then multiplier+=1 end
        local base=level+3*h.primary[0]
        r.volleyMin=(1+base)*multiplier*efficiency//100
        r.volleyMax=(50+base)*multiplier*efficiency//100
    end
    if ss[11]>0 then
        local multiplier=1+ss[11]+piece(h,5,1)+piece(h,63,1)+piece(h,64,1)
        if h.worn[63] and h.worn[64] and h.worn[65] then multiplier+=3 end
        r.bolt=(1+e.roll[3]%50+4*h.primary[2])*multiplier*efficiency//100
    end
    critical(h,r)
    if e.week==5 then r.spellCrit=math.min(100,r.spellCrit+15) end
    if e.week==6 then r.spellCritDamage=math.min(1000,r.spellCritDamage+25) end
    relics.battle(e,r)
    fortune(e,r)
    prophet(e,r)
    explore.prepare(e,r)
end

return {training=training,strength=strength}
