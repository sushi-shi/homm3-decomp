--!strict
-- WoG 73, Enhanced War Machines III. Buy and split multiple machines.
local api = require("./api")

local function rules(_: api.MachineRules, r: api.MachineRulesResult)
    r.mode = "multiple"
    r.prices[0],r.prices[1],r.prices[2] = 1500,750,750
end

local function scenario(_: api.Scenario, r: api.ScenarioResult)
    r.upgradedTent = true
end

local function workshop(e: api.Workshop, r: api.WorkshopResult)
    r.stock = e.stock
    if e.age > 0 then
        if e.factory then r.stock = 2
        elseif not e.built then r.stock = 1
        else
            local batches = math.clamp((150-e.stock)//2,0,e.age)
            r.stock += 2*batches
        end
    end
    r.cost = e.price
    if r.stock == 0 then r.note = "Sold out. New machines arrive on Monday."
    elseif r.cost <= 0 or r.cost > e.gold then r.note = "Not enough gold."
    else
        r.maximum = math.min(r.stock,e.gold//r.cost,math.max(0,1000-e.owned))
        if e.ai then r.autoBuy = if e.factory then math.min(1,r.maximum) else r.maximum end
    end
end

local function stats(e: api.MachineStack, r: api.MachineStackResult)
    if e.machine ~= "catapult" then
        r.count = math.clamp(e.amount+math.max(e.owned-1,0),0,1000)
        if e.machine == "cart" then r.mana = r.count end
    end
end

local function heal(e: api.TentPower, r: api.TentPowerResult)
    local bonus = if e.specialist then 2*e.level else 0
    r.low = math.max(1,(e.skill+1+bonus)*e.tents)
    r.high = math.max(r.low,((e.skill+1)*25+bonus)*e.tents)
    r.rolls = 1
end

return {onScenario=scenario,onMachineRules=rules,onWorkshop=workshop,onMachineStack=stats,onTentPower=heal}
