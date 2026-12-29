--!strict
--@library
local api = require("./api")
local relics = require("./ac_relics")
local workshop = require("./ac_workshop")
local ids = require("./ids")
local artifact = ids.artifact

local function piece(h: api.Adventurer, id: number, bonus: number):number
    return if h.worn[id] then bonus else 0
end

-- 8187 the Grandmaster Mage foresees one damage spell before the battle.
local function prophet(e: api.BattleTraining,r: api.BattleTrainingResult)
    local h=e.leader
    if h.career.path~=2 or h.career.level~=5 then return end
    local one=h.worn
    local chance=3+(if one[73] then 1 else 0)+(if one[74] then 2 else 0)+(if one[138] then 3 else 0)
    if api.draw(0,10)>chance then return end
    local power=api.draw(10,100)+(if one[75] then 40 else 0)+(if one[138] then 40 else 0)
    local id=api.draw(15,23)
    if e.knownDamage[id-15] then r.foresight.spell,r.foresight.power=id,power end
end

-- 5975 acm_Hero_GetArtilleryMinMaxDamage: the shots before the battle, for a
-- hero without a Ballista as well.
local function volley(h: api.Adventurer,efficiency: number,kind: number,subject: number): (number,number)
    local multiplier=1+h.career.skills[20]+piece(h,artifact.ammoCart,1)+piece(h,artifact.speculum,1)
        +piece(h,artifact.spyglass,1)+piece(h,artifact.goldTowerArrow,1)
    -- The condition is an OR. Valeska gets this bonus too, though her
    -- creature specialty is Archers.
    if kind==1 or subject==ids.creature.ballista then multiplier+=1 end
    local base=h.level+3*h.primary[0]
    return (1+base)*multiplier*efficiency//100,(50+base)*multiplier*efficiency//100
end

-- 5097 the bolt of Eagle Eye: what its random number from 0 to 49 is added to,
-- and the multiplier.
local function ray(h: api.Adventurer): (number,number)
    local multiplier=1+h.career.skills[11]+piece(h,5,1)+piece(h,63,1)+piece(h,64,1)
    if h.worn[63] and h.worn[64] and h.worn[65] then multiplier+=3 end
    return 1+4*h.primary[2],multiplier
end

-- The same for one random number.
local function bolt(h: api.Adventurer,efficiency: number,roll: number): number
    local base,multiplier=ray(h)
    return (base+roll)*multiplier*efficiency//100
end

local function training(e: api.BattleTraining,r: api.BattleTrainingResult)
    local h=e.leader
    local count,efficiency=workshop.shots(h,e.plan)
    r.shots,r.efficiency=count,efficiency
    if h.career.skills[20]>0 and h.worn[artifact.ballista] then
        r.volleyMin,r.volleyMax=volley(h,efficiency,e.specialtyKind,e.specialtySubject)
    end
    if h.career.skills[11]>0 then r.boltBase,r.boltTimes=ray(h) end
    relics.battle(e,r)
    prophet(e,r)
end

return {training=training,volley=volley,bolt=bolt}
