--!strict
--@library
local api = require("./api")
local worn = require("./battle_damage").worn
local relics = require("./ac_relics")
local journey = require("./ac_adventure")
local say = require("./text_ac_advanced_classes_skills").say

-- ACM_Calc_Luck_Damage_Chance. The chance is the same for good and bad luck.
-- Four pieces of the Adventurer's set lift the limit of 15%.
local function fortune(n:number, rank:number, specialist:boolean, level:number, complete:boolean):(number,number)
    local size=math.abs(n)
    local chance=if size==0 then 0 else ({4,7,10,12,15})[math.min(size,5)]
    local damage=150+10*math.max(0,n-5)
    if n>5 and complete then chance=math.min(n,15)+10 end
    damage+=({10,15,20,25,30})[rank] or 0
    if specialist then damage+=10+level end
    return chance, damage
end

local function strike(e: api.BattleEstimate, r: api.BattleEstimateResult)
    local source=e.hit.impact.source
    if source.stack.side<0 then return end
    local side=e.hit.teams[source.stack.side]
    local h=side.leader
    if h.hero<0 then
        r.chance,r.damage=fortune(e.luck,0,false,0,false)
    else
        r.chance,r.damage=fortune(e.luck,side.career.skills[9],h.specialty==9,h.level,
            relics.count(worn(h),relics.sets.fortune)==4)
    end
    if e.luck~=0 then
        r.help=say(if e.luck>0 then "AC_Misc.Goodluck" else "AC_Misc.Badluck",{name=source.name})
    end
end

-- 5097. An unprotected stack must retain one hit point. The amount uses
-- the rank and artifacts from deployment, plus the roll before targeting.
local function artillery(e: api.BattleEstimate,r: api.BattleEstimateResult)
    local ray=e.artillery
    if ray.blocked then
        r.help=say("AC_Misc.Magic_Artillery_Prot",{name=e.hit.teams[1-ray.side].name})
        return
    end
    local h=e.hit.teams[ray.side]
    local n=(e.hit.base+ray.bonus)*ray.multiplier*h.efficiency//100
    r.damage=math.clamp(n,0,math.max(0,e.hit.impact.target.hp-1))
    r.help=say("AC_Misc.Magic Artillery 1",{Z1=h.name,damage=r.damage})
end

local function sheet(view: api.HeroSheet,r: api.DetailNote,flags: number)
    local e=view.detail
    if e.topic=="mana" then
        r.text=say("AC_Misc.Spell_Points_hero_screen",{hero=e.name,regenSp=e.amount})
    elseif e.topic=="luck" then
        -- Get_Luck_Moral counts the hero's bonuses without the Hourglass or a cap.
        local h=e.leader
        local n=h.career.skills[9]+e.amount
        for _,id in relics.sets.fortune do n+=view.career.equipped[id] end
        if h.worn[108] then n+=3 end
        if e.grail then n+=2 end
        local chance,damage=fortune(n,h.career.skills[9],h.specialty==9,h.level,
            relics.count(h.worn,relics.sets.fortune)==4)
        local key=if n>0 then "Luck_Positive" elseif n==0 then "Luck_Neutral" else "Luck_Negative"
        r.picture=if n>0 then 11 elseif n==0 then 12 else 13
        r.text=say("AC_Misc."..key,{damage=damage,chance=chance,value=n})
    elseif e.topic=="gathered" and e.leader.career.path==4 and e.leader.career.level==5 then
        local n=e.counts
        r.text=say("AC_Misc.GMAdventurerCreatureBonus",{bonus1=n[0],bonus2=n[1],bonus3=n[2],bonus4=n[3],
            bonus5=n[4],bonus6=n[5],bonus7=n[6]})
    elseif e.topic=="diplomacy" and e.leader.career.skills[4]>0 then
        local chance,extra,price=journey.appeal(e.leader)
        r.text=say("AC_Misc.Diplomacy_4",{Y48=chance,Y49=extra+2,Y35=journey.goldPrice(100,flags,price)})
    end
end

-- 4955 and 5002. Without the skill the complete Vision of the Eagle lets a hero
-- try, but its artifacts alone make the chance.
local function eagle(e: api.BattleCast,r: api.BattleCastResult)
    local h=e.leader
    local ss=h.career.skills
    local rank=ss[11]
    local set=0
    for _,id in {63,64,65} do
        if h.worn[id] then set+=1 end
    end
    if rank==0 and set<3 or not h.worn[0] then return end
    local chance=({40,55,65,75,100})[rank] or 0
    for id,bonus in {[63]=15,[64]=20,[65]=25} do
        if h.worn[id] then chance+=bonus end
    end
    if api.draw(0,100)>chance or e.cast.spell<10 then return end
    local level=e.cast.tier
    if level>=3 and ss[7]<level-2 or e.known then return end
    r.learn=true
    if h.human then
        r.lessonPower=if set==3 and rank>0 then 2 else 1
        r.notice=say("AC_Misc.Eagle_Eye_Spell",{Z1=e.name,value=r.lessonPower})
    end
end

return {sheet=sheet,strike=strike,artillery=artillery,eagle=eagle}
