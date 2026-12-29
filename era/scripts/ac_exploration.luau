--!strict
--@library
local api=require("./api")
local relics=require("./ac_relics")
local stray=require("./ac_workshop").stray
local say=require("./text_ac_advanced_classes_skills").say

local function words(e: api.ScoutStep): {[string]: string | number}
    local him=if e.female then {199131,199133,199135} else {199130,199132,199134}
    return {Z700=e.name, Z701=say(him[1]), Z702=say(him[2]), Z703=say(him[3])}
end

-- 3677 and 3757 the words for a band.
local function band(e: api.ScoutStep,r: api.ScoutStepResult)
    local who=words(e)
    who.Z705=e.plural
    if e.part=="recruit" then
        who.Z704=e.singular
        r.text=say(if e.count==1 then 199140 else 199141,who)
    else
        who.Y47=tostring(e.count)
        r.text=say(199147,who)
    end
end

-- 3834 a won fight teaches a primary skill in four cases of five.
local function trophy(r: api.ScoutStepResult)
    r.prize=api.draw(1,5)-1
    local prize=({"Attack","Defense","SP","Knowledge"})[r.prize]
    if prize then r.victory=say("AC_Misc.Scout_"..prize.."1") end
end

-- 3645-3691. A computer favors its existing troops or its home faction.
local function company(e: api.ScoutStep,r: api.ScoutStepResult)
    local unit=stray(e.strays)
    if api.draw(0,2)==2 or not e.human then
        unit=e.profession//2*14+api.draw(0,13)
        if unit==122 or unit==124 then unit=127 end
        for _=1,2 do
            local troop=e.troops[api.draw(0,6)]
            if troop>=0 then
                unit=troop
                break
            end
        end
    end
    local kin,swamp=api.draw(0,2),api.draw(84,97)
    if e.hero==48 and kin~=0 then unit=45+kin end
    if e.hero==109 and kin~=0 then unit=swamp end
    r.event,r.unit,r.amount="recruit",unit,api.draw(0,2)
end

-- 3720 the monsters that attack: up to 9 for each level and point of attack.
local function patrol(e: api.ScoutStep,r: api.ScoutStepResult)
    local unit=stray(e.strays)
    local kind=unit%14
    -- Each line draws again and forgets what the one before it has drawn.
    local scale=api.draw(1,2)
    if kind<12 then scale=api.draw(2,3) end
    if kind<10 then scale=api.draw(4,6) end
    if kind<5 then scale=api.draw(7,9) end
    local n=e.level*e.attack*scale//3
    if n<50 then n=api.draw(25,75) end
    r.event,r.unit,r.amount="patrol",unit,n
end

-- 3515 to 3595. A step on the map finds something with one chance in 926 at
-- Basic, up to one in 651 at Grandmaster.
local function step(e:api.ScoutStep,r:api.ScoutStepResult)
    local w=e.worn
    local set=relics.count(w,relics.sets.traveler)>=2
    local rank=e.rank
    if rank==0 and (set or e.pendant) then rank=1 end
    if rank==0 then return end
    -- Match the game's sight around the hero on the tile ahead.
    if e.human then r.sight=5+rank end
    local limit=({925,875,825,725,650})[rank]
    if e.specialty then limit-=75+4*e.level end
    if set then limit-=100 end
    if e.pendant then limit-=75 end
    r.limit=math.max(100,limit)
    local n=api.drawApart(0,r.limit)
    if api.draw(0,1)==0 and (n==15 or n==16) then n=5 end
    if n==0 or n>18 or (n==18 and (e.lenses==0 or api.draw(1,4)>e.lenses)) then return end
    if e.water and n>=11 and n<=13 or not e.open then return end

    local who=words(e)
    local own=if e.specialty then 1 else 0
    if n==1 then
        r.mana=api.draw(10,20)+5*own
        r.text,r.picture,r.item=say(199136,who),35,r.mana
    elseif n==2 then
        r.gold=api.draw(1,e.level+1)*200+500
        r.gold+=api.draw(0,1000)+1000*own
        r.text,r.picture,r.item=say(199137,who),6,r.gold
    elseif n==3 or n==4 then
        r.resource=api.draw(0,5)
        r.quantity=(if n==3 then api.draw(1,4) else api.draw(3,8))+2*own
        if r.resource==0 or r.resource==2 then r.quantity=r.quantity*3//2 end
        r.text,r.picture,r.item=say(199135+n,who),r.resource,r.quantity
    elseif n==5 or n==17 then
        company(e,r)
    elseif n==6 or n==7 then
        r.morale,r.luck=n==6,n==7
        r.text,r.picture,r.item=say(199136+n,who),if n==6 then 14 else 11,1
    elseif n==8 then
        r.experience=e.level*150+api.draw(0,500)
        if e.specialty then r.experience+=api.draw(0,1000) end
        for _,level in {15,22,42,50} do if e.level>level then r.experience*=2 end end
        r.text,r.picture,r.item=say(199144,who),17,r.experience
    elseif n==9 then
        r.movement=400
        r.text,r.picture,r.item=say(199145,who),22,21
    elseif n==10 then
        if not e.human then return end
        r.radius=10+3*math.min(rank,3)+3*own
        r.text,r.picture,r.item=say(199146,who),24,21
    elseif n<=13 then
        if e.human then patrol(e,r) end
    elseif n==14 then
        if not e.mithril then return end
        r.resource,r.quantity=7,1+own
        r.text,r.picture,r.item=say(199149),7,r.quantity
    elseif n==15 then
        r.event="treasure"
        r.quality=if api.draw(0,2)==2 then 2 else 1
        r.text,r.picture=say(199150),8
    elseif n==16 then
        if not w[0] then return end
        r.event="study"
        r.maximum=4
        r.text,r.picture=say(199151),9
    else
        r.event="insight"
        r.reward=api.draw(1,6)
        r.quantity=if r.reward==3 or r.reward==5 then 1 else 2
        r.text=say("AC_Misc.scouting_reward",{Z700=e.name, Z5=say("AC_Misc."..({"Magic_Strength","Spell_Damage",
            "Spell_Crit_Chance","Spell_Crit_Damage","Physical_Crit_Chance","Physical_Crit_Damage"})[r.reward])})
    end
end

local function scout(e: api.ScoutStep,r: api.ScoutStepResult)
    if e.part=="step" then step(e,r) elseif e.part=="prize" then trophy(r) else band(e,r) end
end

return {scout=scout}
