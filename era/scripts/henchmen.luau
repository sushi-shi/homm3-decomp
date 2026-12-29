--!strict
--@library
-- The map holds the companion, not an eighth army slot.
local api = require("./api")
local say = require("./text_wog_29").say
local more = require("./text_hench_29_wog_henchmen").say
local setup = require("./hench_options")
local valid = require("./wog").valid
local reserve = {12250,21000,26250,28000,26250,21000,12250,14700}
local units = require("./ids").creature
local function tier(id: number,level: number): number
    if (132<=id and id<=135) or (150<=id and id<=158) or (160<=id and id<=163) or id==196 then
        return 8
    end
    return math.clamp(level+1,1,7)
end

local function limit(t: number): number
    return if t==8 then 147000 else t*17500
end

local function texts(e: api.HenchTexts,r: api.HenchTextsResult)
    r.help,r.cannot,r.ask = say(149000),say(149009),say(149001)
    r.choose,r.dismiss,r.decline,r.poor = say(149002),say(149003),say(149004),say(149008)
    if not e.settings.enhanced then return end
    r.title,r.give,r.none = more("henchmen.strings.bannerTitle"),more("henchmen.strings.bannerToHench"),
        more("henchmen.strings.bannerNone")
    for i,key in {"hp","attack","defence","damage","speed","experience","reduce","block","retaliation"} do
        r.effects[i-1]=more("wog.240."..key)
    end
    r.effects[9],r.effects[10]=more("henchmen.strings.bannerToHero"),more("era.buttons.cancel")
end

local function emissary(id: number): boolean
    return 160<=id and id<=163
end

-- A computer hero takes the best shooter, by shots and then by fight value.
-- An army without a common creature leaves the choice to the battlefield.
local function best(e: api.HenchSelect,army: boolean): number
    local unit,shots,value=-1,0,0
    local function look(id: number,ammo: number,fight: number)
        if valid(id) and (ammo>shots or (ammo==shots and fight>value)) then
            unit,shots,value=id,ammo,fight
        end
    end
    if army then
        for i=0,6 do look(e.troops[i].unit,e.shots[i],e.troops[i].fight) end
    else
        for i=0,20 do look(e.field[i].unit,e.field[i].shots,e.field[i].fight) end
    end
    return unit
end

local function selectUnit(e: api.HenchSelect,r: api.HenchSelectResult)
    local s,old,new = e.settings,e.npc,r.npc
    if e.slot == -2 then
        new.unit,new.status,new.experience=-1,"declined",0
        -- The banner goes with the henchman and does not come back.
        if s.ranks then
            new.stackXP=0
            if s.banners then new.banner=-1 end
        end
        return
    end
    -- Emissaries can not serve, but one can stay with the hero on its own.
    local qty,envoy=0,false
    for i=0,6 do
        local c=e.troops[i]
        if c.unit>=0 and c.count>0 then
            if emissary(c.unit) then envoy=true else qty+=c.count end
        end
    end
    if not e.human then
        new.unit=best(e,qty>0)
        new.status=if new.unit<0 then "new" else "active"
        if s.banners and old.banner<0 and e.hasBanner then
            new.banner,r.banner=api.draw(0,8),true
        end
        return
    end
    -- The replaced henchman of the Enhanced Henchmen mod joins the army.
    if qty+(if envoy or e.empty then 1 else 0)<2 and
        not (qty==1 and s.returnUnit and old.status=="active") then return end
    for i=0,6 do
        r.slots[i]=e.troops[i].unit>=0 and e.troops[i].count>0 and not emissary(e.troops[i].unit)
    end
    local k=e.slot
    if k<0 or not r.slots[k] then return end
    r.remove=k
    new.unit,new.status=e.troops[k].unit,"active"
    new.experience=old.experience-old.experience*s.loss//100
    if s.ranks then new.stackXP=e.troops[k].experience end
    if old.status=="active" and s.returnUnit then r.give=old.unit end
end

local function single(value: number): number
    local v = string.unpack("<f",string.pack("<f",value))
    assert(type(v)=="number")
    return v
end

local function stats(e: api.HenchStats,r: api.HenchStatsResult)
    local s,n=e.settings,e.npc
    if n.unit<0 then return end
    local fight = if e.fight>=13 then e.fight elseif e.ai>=13 then e.ai else 650
    local rate=if s.scaled then math.floor(single(single(fight)^single(3/5)))*3//10*10 else fight*8//100
    rate=math.max(rate,3)
    local xp=math.clamp(n.experience+math.max(0,e.level-1)*s.level+math.max(0,e.day-1)*s.daily,0,2147483647)
    r.level,r.experience,r.requirement=xp//rate+1,xp,rate
    r.price=if e.human then math.clamp(e.gold*r.level//5,0,2147483647) else 0
    local ad,damage,speed=100+xp//25,100+xp*100//rate,100+xp//50
    r.attack=math.clamp((e.attack+xp//250)*ad//100-e.attack,0,1000000)
    r.defense=math.clamp((e.defense+xp//250)*ad//100-e.defense,0,1000000)
    r.low=math.clamp((e.low+1)*damage//100-e.low,0,1000000)
    r.high=math.clamp((e.high+2)*damage//100-e.high,0,1000000)
    r.health=math.clamp(e.health*damage//100+50-e.health,0,1000000)
    r.speed=math.clamp((e.speed+xp//1000)*speed//100-e.speed+math.max(0,e.tactics),0,99)
    if s.ranks then
        local t=tier(n.unit,e.tier)
        r.stackXP=math.min(n.stackXP*(if e.human then 1 else e.difficulty+1),limit(t)+reserve[t])
    end
    if s.extra>0 and e.spells>0 then r.bonusCasts=math.max(0,e.knowledge-1)//s.extra end
    r.bonusDamage=(e.power-1)*s.magic
    r.guards=if s.guards and n.unit==units.santaGremlin then math.min(1000000,r.level) else 1
    r.hint=say("wog.49.hint",{lv=r.level})
    r.revive=say(149007,{Y3=r.level,Y4=r.price})
    local state=if n.status=="active" then "" else say(149005).."\n"
    if s.ranks then
        local line=more("henchmen.strings.rank",{lv=e.rank})
        if s.banners then
            line..=more("henchmen.strings.banner")..more("henchmen.strings.banner_"..n.banner)
        end
        state=line.."\n"..state
    end
    r.info=say(149006,{Y3=r.level,V7215=rate,Y4=rate-xp%rate,Y11=xp,W117=n.experience,Y2=xp-n.experience,
        Y5=e.attack+r.attack,Y6=e.defense+r.defense,Y7=e.health+r.health,
        Y8=e.low+r.low,Y9=e.high+r.high,Y10=e.speed+r.speed-math.max(0,e.tactics),Z1=state})
    if e.offer then r.info..="\n{"..say(149002).."}" end
end

local function reward(e: api.HenchReward,r: api.HenchRewardResult)
    local s,n=e.settings,e.npc
    if not s.enhanced then
        -- A computer hero trains a henchman that fell, or that it does not have.
        if e.human and n.status~="active" then return end
        r.npc.experience=math.min(2147483647,n.experience+api.draw(6,10))
        return
    end
    if n.unit>=0 and not e.alive then
        r.npc.status="dead"
        if s.ranks then r.npc.stackXP=0 end
    end
    if e.human and (n.unit<0 or not e.alive) then return end
    if s.campaign and e.gain<=0 then return end
    local xp=s.base+api.draw(0,s.random)+math.floor(math.sqrt(e.gain))*s.battlePercent//100+e.level*s.perLevel
    xp=math.clamp(xp,s.minimum,s.maximum)
    if not e.human then xp=xp*s.ai//100 end
    r.npc.experience=math.min(2147483647,n.experience+xp)
    if s.ranks and e.alive and n.unit>=0 then
        local t=tier(n.unit,e.tier)
        local cap=limit(t)*math.max(20,55-5*t)//100
        local value=if n.unit==56 or n.unit==57 then e.gain//2 else e.gain
        local gain=math.min(cap,value)
        if n.banner==5 then gain=gain*3//2 end
        r.npc.stackXP=math.min(limit(t)+reserve[t],n.stackXP+gain)
    end
end

-- The file of Enhanced Henchmen has the name of WoG's and replaces it, so with that mod
-- the rules of WoG rest and draw nothing.
local function handlers(enhanced: boolean)
    local idle=not enhanced and api.profile.enhanced_henchmen~=nil
    return {
        onHenchRules=function(_: api.HenchRules,r: api.HenchRulesResult)
            if not idle then setup.configure(r.settings,enhanced) end
        end,
        onHenchTexts=function(e: api.HenchTexts,r: api.HenchTextsResult) if not idle then texts(e,r) end end,
        onHenchSelect=function(e: api.HenchSelect,r: api.HenchSelectResult) if not idle then selectUnit(e,r) end end,
        onHenchStats=function(e: api.HenchStats,r: api.HenchStatsResult) if not idle then stats(e,r) end end,
        onHenchReward=function(e: api.HenchReward,r: api.HenchRewardResult) if not idle then reward(e,r) end end,
    }
end
return table.freeze({handlers=handlers})
