--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local roster = require("./rival_roster")
local aid = require("./computer_aid")

local unit = C.creature
local maxStock = 2147483647
local supporters = {"rival_recovery", "rival_handicaps", "rival_difficulty"}

local function valuePits(e: E.Creature, r: E.CreatureResult)
    if e.id == unit.pitFiend then r.value = math.min(1000000, r.value * 6 // 5) end
end

local function demon(id: number): boolean
    return id == unit.demon or id == unit.hornedDemon
end

local function eligible(stack: E.AITroop, e: E.AISacrifice): boolean
    local id = stack.unit
    local limit = if stack.faction == 3 then 2 else 5
    return id >= 0 and stack.count > 0 and stack.hp > 0 and stack.alive
        and stack.tier >= 0 and stack.tier < limit and id ~= e.specialty and id ~= e.specialtyUpgrade
        and not demon(id) and id ~= unit.pitLord
end

-- Pick one stack. If the army is full, the sacrifice must vacate its
-- slot. Otherwise spend only enough hit points for whole demons.
local function demons(e: E.AISacrifice, r: E.AISacrificeResult)
    local demonHP = e.health[unit.demon]
    if demonHP <= 0 then return end
    local room = false
    local budget = 0
    for i = 0, #e.army - 1 do
        local stack = e.army[i]
        if stack.unit == unit.pitLord and stack.count > 0 then
            local hp = G.measure("power", 0, {level = stack.tier + 1})
            budget = math.min(maxStock * maxStock, budget + stack.count * hp)
        end
        if stack.unit < 0 or demon(stack.unit) then room = true end
    end
    if budget < demonHP then return end
    local cost = 0
    for i = 0, #e.army - 1 do
        local stack = e.army[i]
        if not eligible(stack, e) then continue end
        local count = math.min(stack.count, budget // stack.hp)
        local gain = math.min(maxStock, count * stack.hp // demonHP)
        if gain == 0 or (not room and count < stack.count) then continue end
        local payment = if room then math.ceil(gain * demonHP / stack.hp) else stack.count
        local spent = payment * stack.hp
        if gain > r.gain or (gain == r.gain and spent < cost) then
            cost = spent
            r.slot = i
            r.count = payment
            r.product = unit.demon
            r.gain = gain
        end
    end
end

-- Recovery runs once on the winner before sacrifices. Field recovery
-- can refill an empty slot. Difficulty aid requires survivors and can
-- improve the allowance, never add a second share of the same losses.
local function recover(e: E.ArmyRecovery, r: E.ArmyRecoveryResult)
    if e.phase ~= "recover" or not roster.firstEnabled(supporters) then return end
    local field = G.enabled("rival_recovery")
    local rank = if e.attacker and G.enabled("rival_difficulty") then aid.recoveryLevel(e.options.ai) else 0
    if e.attacker and e.beforeMana >= 0 and G.enabled("rival_handicaps") then r.returnMana = true end

    for i = 0, #e.original - 1 do
        local old, now = e.original[i], e.survivors[i]
        if old.unit < 0 or old.tier < 0 or (now.unit >= 0 and now.unit ~= old.unit)
            or old.count <= now.count then continue end
        local lost = old.count - now.count
        if field then
            r.restore[i] = G.measure("health", lost, {of = "rival_recovery", level = old.tier + 1, high = lost})
        end
        if rank > 0 and now.count > 0 then
            local returned = G.measure("health", lost, {
                of = "rival_difficulty", rank = rank, level = old.tier + 1, high = lost,
            })
            r.restore[i] = math.max(r.restore[i], returned)
        end
    end
end

local function passage(e: E.AdventureEnd, r: E.AdventureEndResult)
    if e.arrived and not e.visit.human and e.visit.object == 45 then r.task = "passage" end
end

return table.freeze({valuePits = valuePits, demons = demons, recover = recover, passage = passage})
