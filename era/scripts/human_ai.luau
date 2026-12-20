--!strict
--@setting 3
-- Bit 0 preserves custom scenarios. Bit 1 replaces weak starting heroes.
local api = require("./api")
local heroes = require("./ai_heroes")
local conf = require("./ai_settings")

local function plan(e:api.AIPlan,r:api.AIPlanResult,flags:number)
    if e.tyrant then return end
    r.enabled=true
    local advanced=e.generated or not bit32.btest(flags,1)
    r.replace=advanced and bit32.btest(flags,2) and e.day==1
    r.equipment=advanced and api.profile.ai_artifacts~=nil
    local transfer=api.profile.ai_troops
    if advanced and transfer then
        r.troops=true
        r.open=bit32.btest(transfer,4)
        r.upgrades=math.min(2,bit32.band(transfer,3))
    end
    r.hires=math.clamp(api.profile.ai_hiring or 0,0,e.limit)
    if api.profile.ai_handicaps~=nil then
        r.mana=math.clamp(api.profile.ai_handicaps or 0,0,2)
        r.gold,r.income,r.experience=conf.gold,conf.income,conf.experience
        r.growth=conf.neutralGrowth
    end
    if api.profile.ai_behavior~=nil then
        r.recover=math.clamp(api.profile.ai_behavior or 0,0,100)
        r.skills,r.trade=conf.replaceSkills,conf.trade
        r.demons,r.necromancy=conf.demonFarm,conf.necromancy
    end
end
local function rank(e:api.AIHero,r:api.AIHeroResult)
    r.specialty=heroes.specialty(e.ability,e.subject)
    local p=e.primary
    local level=6*r.specialty//100
    r.worth=e.level*level+p[0]*3//2+p[1]*3//2+p[2]+p[3]-math.max(0,p[3]-18)//2
end
return {onAIPlan=plan,onAIHero=rank}
