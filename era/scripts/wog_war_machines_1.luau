--!strict
-- WoG 54, Enhanced War Machines I. Per-hero upgrades at the blacksmith.
local api = require("./api")

local function rules(_: api.MachineRules, r: api.MachineRulesResult)
    r.mode = "upgrade"
end

local function workshop(e: api.Workshop, r: api.WorkshopResult)
    if e.factory or e.owned < 1 then return end
    r.upgrade = true
    local divisor = if e.machine == "ballista" then 5 elseif e.machine == "tent" then 3 else 4
    local level = e.owned+1
    r.cost = e.price*level//divisor
    if e.upgrades >= 3 then r.note = "This workshop has made its three upgrades today."
    elseif level > e.level then r.note = "Reach hero level "..level.." to upgrade again."
    elseif not e.ai and r.cost > e.gold then r.note = "Not enough gold for the upgrade."
    else
        r.maximum = 1
        if e.ai then r.cost,r.autoBuy = 0,1 end
    end
end

local function stats(e: api.MachineStack, r: api.MachineStackResult)
    if e.machine == "catapult" then
        if e.skill > 0 then
            r.count = 1
            r.health = 550+e.skill^2*50+50*(e.level-1)
            r.low,r.high,r.shots = 5,200,2^e.skill
            r.fireball = true
        end
    elseif e.machine == "ballista" then
        r.health = e.owned*50+200
        r.damagePercent = 80+(e.skill+e.owned)*20
        r.speedLoss = e.skill
    elseif e.machine == "tent" then r.health = 125+e.owned*25
    elseif e.machine == "cart" then
        r.health = 90+e.owned*10
        r.mana = e.owned
    end
end

local function heal(e: api.TentPower, r: api.TentPowerResult)
    local power = (e.skill+1)*(80+20*(e.skill+e.owned))//4
    power += math.max(e.tents-1,0)*power//10
    r.low,r.high,r.rolls = power,power,1
end

return {onMachineRules=rules,onWorkshop=workshop,onMachineStack=stats,onTentPower=heal}
