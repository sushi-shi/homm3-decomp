--!strict
--@setting 100
-- Percentage of Human AI's usual recovery after computer-only battles.
local api = require("./api")
local conf = require("./ai_settings")
local id = require("./ids")
local s, m = id.skill,id.creature
local bad = {s.scouting,s.eagleEye,s.estates,s.scholar,s.navigation,s.ballistics,s.artillery,s.firstAid,
    s.learning,s.fireMagic,s.waterMagic,s.sorcery,s.luck,s.tactics,s.resistance,s.archery,s.leadership,
    s.diplomacy,s.necromancy,s.mysticism}
local good = {s.offence,s.earthMagic,s.armorer,s.archery,s.wisdom,s.airMagic,s.waterMagic,s.pathfinding,
    s.logistics,s.leadership,s.diplomacy,s.tactics,s.resistance,s.intelligence}
local machines={s.ballistics,s.artillery,s.firstAid}

local function adapt(e:api.AIPromotion,r:api.AIPromotionResult)
    if not conf.replaceSkills or e.rank<1 or e.rank>2 then return end
    local town=e.faction
    local tactics=town==4 or town==6 or town==7
    local archery=town==2 or town==6
    local remagic=api.profile.es_remagic~=nil
    local function preserve(skill:number):boolean
        if e.ability==0 and e.subject==skill and skill~=s.navigation and skill~=s.eagleEye and
            skill~=s.estates and skill~=s.artillery and skill~=s.firstAid then return true end
        if skill==s.leadership then return town~=4 end
        if skill==s.diplomacy then return e.rank==1 and (r.skills[s.leadership]>0 or town==3) end
        if skill==s.tactics then return tactics end
        if skill==s.resistance then return town==1 end
        if skill==s.archery then return archery end
        if skill==s.waterMagic then return remagic end
        if skill==s.necromancy then return town==4 end
        return false
    end
    local function learn(skill:number):boolean
        if e.banned[skill] or r.skills[skill]>0 then return false end
        if skill==s.archery then return archery end
        if skill==s.tactics then return tactics end
        if skill==s.resistance then return town==1 end
        if skill==s.leadership then return town~=4 end
        if skill==s.diplomacy then return r.skills[s.leadership]>0 end
        if skill==s.airMagic and remagic then return e.ability==3 and bit32.btest(e.schools,1) end
        if skill==s.waterMagic and not remagic then return e.ability==3 and bit32.btest(e.schools,4) end
        return true
    end
    for _,skill in bad do
        if r.skills[skill]==0 or preserve(skill) then continue end
        for _,target in good do
            if learn(target) then
                r.skills[target],r.skills[skill]=r.skills[skill],0
                if api.profile.wog_warfare and table.find(machines,skill) then
                    for _,member in machines do r.skills[member]=0 end
                end
                break
            end
        end
    end
end

local function add(r:api.AIRecoveryResult,unit:number,count:number,upgrade:number):boolean
    if count<1 or unit<0 then return false end
    local free=-1
    for i=0,6 do
        if r.units[i]==unit or r.units[i]==unit+1 then
            local amount=if r.units[i]==unit then count else upgrade
            r.counts[i]=math.min(2147483647,r.counts[i]+amount)
            return amount>0
        end
        if free<0 and r.counts[i]==0 then free=i end
    end
    if free<0 then return false end
    r.units[free],r.counts[free]=unit,math.min(2147483647,count)
    return true
end

local function revive(e:api.AIRecovery,r:api.AIRecoveryResult)
    local pits,count,hp=0,0,0
    local rows: {api.AITroop}={}
    for i=0,6 do
        local old,now,foe=e.original[i],e.survivors[i],e.enemies[i]
        rows[i]=now
        hp+=foe.count*foe.hp
        count+=foe.count
        local lost=old.count-now.count
        if lost>0 and (old.unit==now.unit or now.unit<0 or now.unit==m.werewolf) then
            if old.tier>=0 and old.tier<3 then lost=lost*(old.tier+2)//(old.tier+3) end
            local restore=lost*e.recover//100
            if restore>0 then
                r.units[i],r.counts[i]=old.unit,now.count+restore
                rows[i]=old
            end
        end
        if r.units[i]==m.pitLord then pits+=r.counts[i] end
    end
    if e.demons and pits>0 and e.demonHP>0 then
        local best,chosen=0,-1
        for i=0,6 do
            local t=rows[i]
            if t.unit<0 or t.hp<=0 or not t.alive or t.tier>=(if t.faction==3 then 2 else 5) then continue end
            if e.specialty>=0 and (t.unit==e.specialty or t.upgrade==e.specialty) then continue end
            local power=math.min(t.hp*r.counts[i],pits*50)
            if power>best then best,chosen=power,i end
        end
        local raised=best//e.demonHP
        if chosen>=0 and raised>0 and add(r,m.demon,raised,raised) then
            r.counts[chosen]-=best//rows[chosen].hp
            if r.counts[chosen]<=0 then r.units[chosen],r.counts[chosen]=-1,0 end
        end
    end
    if e.raised>=0 and e.raisedHP>0 and e.percent>0 and e.necromancy>0 then
        local ratio=math.min(1,e.percent/1000000*e.necromancy/100)
        local raised=math.min(math.floor(count*ratio),math.floor(hp*ratio/e.raisedHP))
        add(r,e.raised,raised-1,math.max(0,raised*2//3-1))
    end
end

local function trade(e:api.AITreasury,r:api.AITreasuryResult)
    if e.phase~="endturn" or not conf.trade then return end
    for i=0,5 do
        local bulk=i==0 or i==2
        local excess=r.funds[i]-(if bulk then conf.ordinary else conf.rare)
        if excess>0 then
            r.funds[i]-=excess
            r.funds[6]=math.min(2147483647,r.funds[6]+excess*(if bulk then 75 else 150))
        end
    end
end

local function passage(e:api.AIPassage,r:api.AIPassageResult)
    r.visits=if e.previous-e.current==1 then math.min(3,e.visits+1) else 0
    r.stop=r.visits>2
end

return {onAIPromotion=adapt,onAIRecovery=revive,onAITreasury=trade,onAIPassage=passage}
