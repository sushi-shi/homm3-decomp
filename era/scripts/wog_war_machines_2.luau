--!strict
-- WoG 55, Enhanced War Machines II. Deploy field catapults by Ballistics rank.
local api = require("./api")
local c = require("./ids").creature

local function rules(_: api.MachineRules, r: api.MachineRulesResult)
    r.mode,r.cartMovement,r.extraLimit = "field",10,1
    for i=0,2 do r.prices[i] = 1000 end
end

local function creature(e: api.Creature, r: api.CreatureResult)
    if e.id == c.ballista then r.minDamage,r.maxDamage = 4,6
    elseif e.id == c.ammoCart or e.id == c.firstAidTent then r.hitPoints = 150 end
end

local function description(e: api.Description, r: api.DescriptionResult)
    if e.kind ~= "creature" then return end
    if e.id == c.catapult then r.text = "Ballistics deploys field catapults with a chance to slay one extra creature."
    elseif e.id == c.firstAidTent then r.text = "Heals and revives troops in damaged stacks."
    elseif e.id == c.ammoCart then r.text = "Restores 10 movement points per step on land." end
end

local function stats(e: api.MachineStack, r: api.MachineStackResult)
    if e.machine == "catapult" and e.skill > 0 then
        r.count,r.health,r.shots = e.skill,250,24
        r.low,r.high = 5,math.clamp(10+e.attack+e.defense,5,1000)
        r.crit = math.clamp(e.level*r.count//2,0,74)+1
        if e.trained then r.penetration,r.noRange = 50,true end
    end
end

local function heal(e: api.TentPower, r: api.TentPowerResult)
    local defense = math.max(0,e.defense)
    r.low,r.high = e.skill+1+defense,25*(e.skill+1)+defense
    r.step,r.rolls = e.skill+1,e.tents
end

return {onCreature=creature,onMachineRules=rules,onMachineStack=stats,onTentPower=heal,onDescription=description}
