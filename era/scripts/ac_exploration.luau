--!strict
--@library
local api=require("./api")
local relics=require("./ac_relics")
local draw=require("./framework").draw
local growth={
    {25,15,10,8,6,4,1},{30,20,14,11,8,6,1},{40,25,18,14,10,8,2},
    {50,30,21,17,12,10,2},{60,35,25,20,15,12,3},{70,40,30,25,20,15,4},
}
local function weekly(e:api.WeeklyGear,r:api.WeeklyGearResult)
    if e.phase~=0 then return end
    if e.worn[107]>0 then r.experience+=1000 end
    if e.path~=4 or e.career~=5 then return end
    local bonus=0
    if e.worn[164]>0 and e.worn[166]>0 and e.worn[167]>0 then
        bonus=math.min(5,e.victories//20)
    end
    for i=0,6 do
        local group=e.troops[i]
        if group.unit<0 or group.count==0 then continue end
        local limit=growth[bonus+1][group.level+1] or 1
        r.extra[i]+=math.min(limit,group.count*(3+bonus)//100)
    end
end

local function scout(e:api.ScoutStep,r:api.ScoutStepResult)
    local skill=e.rank
    local w=e.worn
    local set=relics.count(w,relics.sets.traveler)>=2
    if skill==0 and (set or w[101]) then skill=1 end
    if skill==0 then return end
    local limit=({925,875,825,725,650})[skill]
    if e.specialty then limit-=75+4*e.level end
    if set then limit-=100 end
    if w[101] then limit-=75 end
    local n=e.seed%math.max(100,limit)
    local roll=e.roll
    if (n==15 or n==16) and roll[0]%2==0 then n=5 end
    local level=math.max(e.level,1)
    if n==1 then r.mana=10+roll[0]%11
    elseif n==2 then r.gold=(1+roll[0]%level)*200+500+roll[1]%1001
    elseif n==3 or n==4 then
        r.resource=roll[0]%6
        r.quantity=if n==3 then 1+roll[1]%4 else 3+roll[1]%6
        if r.resource==0 or r.resource==2 then r.quantity=r.quantity*3//2 end
    elseif n==5 or n==17 then
        r.event="recruit"
        r.tier=6
        r.unit=-1
        if not e.human or roll[1]%3==2 then
            r.unit=e.profession//2*14+roll[0]%14
            if r.unit==122 or r.unit==124 then r.unit=127 end
        end
        if e.localTroop>=0 then r.unit=e.localTroop end
        if e.hero==48 and roll[2]%3~=0 then r.unit=45+roll[2]%3 end
        if e.hero==109 and roll[2]%3~=0 then r.unit=84+roll[0]%14 end
        r.drawGrowth=roll[2]//3%3
    elseif n==6 then r.morale=true
    elseif n==7 then r.luck=true
    elseif n==8 then r.experience=(level*150+roll[0]%501)*(if level>15 then 2 else 1)
    elseif n==9 then r.movement=400
    elseif n==10 then r.radius=10+3*math.min(skill,3)
    elseif n>=11 and n<=13 and e.human then
        r.event="patrol"
        r.tier=6
        r.unit=-1
        r.prize=roll[1]%5
    elseif n==14 and e.mithril then
        r.resource=7
        r.quantity=1
    elseif n==15 then
        r.event="treasure"
        r.quality=if roll[1]%3==2 then 2 else 1
    elseif n==16 and w[0] then
        r.event="study"
        r.maximum=math.min(4,2+e.wisdom)
    elseif n==18 then
        local lenses=(if w[52] then 1 else 0)+(if w[53] then 1 else 0)
        if roll[0]%4>=lenses then return end
        r.event="insight"
        r.reward=roll[1]%6+1
        local name=({"magic strength","spell damage","spell critical chance",
            "spell critical damage","physical critical chance","physical critical damage"})[r.reward]
        r.quantity=if r.reward==3 or r.reward==5 then 1 else 2
        r.text="Scouting improved your "..name.." by "..r.quantity.."."
    end
end

local function prepare(e:api.BattleTraining,r:api.BattleTrainingResult)
    local h=e.leader
    local d=h.discoveries
    r.strength+=d[0]
    r.sets.power=math.min(1000,r.sets.power+d[1])
    r.spellCrit=math.min(100,r.spellCrit+d[2])
    r.spellCritDamage=math.min(1000,r.spellCritDamage+d[3])
    r.critical=math.min(100,r.critical+d[4])
    r.criticalDamage=math.min(1000,r.criticalDamage+d[5])
    if h.career.path==3 then
        r.battleCry=10
        r.openSpell=true
    elseif h.career.path==5 then
        r.initiative=50
        r.protection=50
    elseif h.career.path==6 then
        r.defensePool=math.min(1000,4*h.level)
    end
    if h.career.skills[3]==0 or not h.worn[52] or not h.worn[53] then return end
    local pick=e.roll[5]%4
    local _,roll=draw(e.roll[4]*65536+e.roll[6],0,65535)
    local score=1+roll%4+h.level//10
    if pick==0 then r.attack+=score
    elseif pick==1 then r.defense+=score
    elseif pick==2 then
        score=3+roll%5+h.level//7
        r.health+=score
    else
        score=1+roll%2+h.level//20
        r.speed=math.min(20,r.speed+score)
    end
    r.lucky..=(if r.lucky=="" then "" else "\n").."Scouts prepared your troops. +"..score.." "..({"attack","defense","health","speed"})[pick+1]
end

return {weekly=weekly,scout=scout,prepare=prepare}
