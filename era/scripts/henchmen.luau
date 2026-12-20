--!strict
--@library
-- The map holds the companion, not an eighth army slot.
local api = require("./api")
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

local function selectUnit(e: api.HenchSelect,r: api.HenchSelectResult)
    local s,old,new = e.settings,e.npc,r.npc
    if e.slot == -2 then
        new.unit,new.status,new.experience,new.stackXP,new.banner=-1,"declined",0,0,-1
        return
    end
    local qty,best,shots,value=0,-1,0,0
    for i=0,6 do
        local c=e.troops[i]
        qty+=c.count
        if c.count>0 and valid(c.unit) then
            r.slots[i]=true
            if e.shots[i]>shots or (e.shots[i]==shots and c.fight>value) then
                best,shots,value=i,e.shots[i],c.fight
            end
        end
    end
    if not e.human then
        if best<0 then return end
        new.unit,new.status=e.troops[best].unit,"active"
        if s.banners and s.ranks and old.banner<0 and (e.hasBanner or s.free) then
            new.banner,r.banner=e.roll%9,not s.free
        end
        return
    end
    if qty<=1 then
        for i=0,6 do r.slots[i]=false end
        return
    end
    local k=e.slot
    if k<0 or not r.slots[k] then return end
    r.remove=k
    new.unit,new.status=e.troops[k].unit,"active"
    new.experience=old.experience-old.experience*s.loss//100
    new.stackXP=if s.ranks then e.troops[k].experience else 0
    if old.status=="active" and s.returnUnit then r.give=old.unit end
    if s.ranks and s.banners and s.free and old.banner<0 then new.banner=0 end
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
    if n.unit==units.santaGremlin then
        r.guard=if e.faction==1 then units.dwarf elseif e.faction==8 then units.pixie else e.faction*14
        r.count=if s.guards then math.min(1000000,r.level) else 1
    end
end

local function reward(e: api.HenchReward,r: api.HenchRewardResult)
    local s,n=e.settings,e.npc
    if n.status~="active" then return end
    if not e.alive then
        r.npc.status,r.npc.stackXP="dead",0
        if e.human then return end
    end
    if s.campaign and e.gain<=0 then return end
    local xp=s.base+e.roll%(s.random+1)+math.floor(math.sqrt(e.gain))*s.battlePercent//100+e.level*s.perLevel
    xp=math.clamp(xp,s.minimum,s.maximum)
    if not e.human and s.enhanced then xp=xp*s.ai//100 end
    r.npc.experience=math.min(2147483647,n.experience+xp)
    if s.ranks and e.alive then
        local t=tier(n.unit,e.tier)
        local cap=limit(t)*math.max(20,55-5*t)//100
        local value=if n.unit==56 or n.unit==57 then e.gain//2 else e.gain
        local gain=math.min(cap,value)
        if n.banner==5 then gain=gain*3//2 end
        r.npc.stackXP=math.min(limit(t)+reserve[t],n.stackXP+gain)
    end
end

local function handlers(enhanced: boolean)
    local function rules(_: api.HenchRules,r: api.HenchRulesResult)
        if enhanced or not r.settings.enhanced then setup.configure(r.settings,enhanced) end
    end
    return {onHenchRules=rules,onHenchSelect=selectUnit,onHenchStats=stats,onHenchReward=reward}
end
return table.freeze({handlers=handlers})
