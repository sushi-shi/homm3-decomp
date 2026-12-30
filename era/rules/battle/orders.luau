--!strict
-- What an order leaves behind once it is carried out: the rage of Demons, the
-- drive of Cavaliers, one more shot or one more blow.
local E = require("../api/events")
local C = require("../api/catalog")
local Combat = require("../api/combat")
local H = require("../api/hex")
local T = require("../api/text")
local W = require("../api/world")
local State = require("../api/state")
local ui, unit, trait = W.ui, C.creature, C.trait

-- The hex where a stack began to move.
local start = State.stack("orders.start")
local movers = {unit.sharpshooter, unit.cavalier}
local function depart(e: E.Aiming, _: E.AimingResult)
    local stack = e.stack
    if e.order == "move" and stack and table.find(movers, stack.creature) then start:set(stack, stack.hex) end
end

-- How far a stack has come. Nothing for one that did not get where it was
-- sent, because a moat or quicksand held it, and nothing during the tactics.
local function walked(e: E.Ordered, stack: W.Stack): number
    if e.order ~= "move" or e.battle.placement or not stack.alive
        or (stack.hex ~= e.hex and stack.front ~= e.hex) then return 0 end
    return H.distance(start:get(stack), stack.hex)
end

-- The hexes of the last ride. Each gives 2% more damage until the next one.
local hexes = State.stack("momentum.hexes")
local function ride(e: E.Ordered, _: E.OrderedResult)
    local riders = e.stack
    if not riders or riders.creature ~= unit.cavalier then return end
    local distance = walked(e, riders)
    if distance > 0 then hexes:set(riders, math.min(distance, 30)) end
end

local function ridden(stack: W.Stack): number
    return if stack.creature == unit.cavalier then hexes:get(stack) else 0
end

-- Whom an extra blow or shot is aimed at: the enemies who weigh most, and
-- among equals the nearest. A follow-up blow reaches only who stands beside.
local function prey(battle: W.Battle, stack: W.Stack, beside: boolean): W.Stack?
    local target: W.Stack?, worth: C.Amount, apart: C.Amount = nil, -1, 0
    for _, enemy in ipairs(battle:stacks(Combat.enemy(stack.side))) do
        if not enemy.alive or enemy.control == stack.side or enemy:is(trait.siegeWeapon)
            or (beside and H.gap(stack, enemy) ~= 1) then continue end
        local kind, distance = W.game:creature(enemy.creature), H.distance(stack.hex, enemy.hex)
        local value = math.max(1, if kind then kind.fightValue else 0) * enemy.count
        if value > worth or (value == worth and distance < apart) then
            target, worth, apart = enemy, value, distance
        end
    end
    return target
end

-- Who fights for the enemy or runs amok gets no order from its own side.
local function obedient(stack: W.Stack): boolean
    return stack.alive and not stack.disabled and stack.control == stack.side and stack:effect(C.spell.berserk) == 0
end

local function pivot(e: E.Ordered, _: E.OrderedResult)
    local bows = e.stack
    if not bows or bows.creature ~= unit.sharpshooter or walked(e, bows) ~= 1
        or not obedient(bows) or not bows.armed then return end
    local target = prey(e.battle, bows, false)
    if not target then return end
    ui:log(T.maneuver.shot({unit = bows.name}))
    bows:shoot(target)
end

-- Rogues who kill a soldier during their own order strike once more.
local bloody = State.stack("cutthroats.kill")
local function slay(e: E.TroopsLost, _: E.TroopsLostResult)
    local rogues, victims, acting = e.source, e.stack, e.battle.active
    if rogues and rogues.creature == unit.rogue and acting and acting.id == rogues.id
        and victims.slot > 0 and victims.control ~= rogues.control then bloody:mark(rogues, true) end
end

local function pursue(e: E.Ordered, _: E.OrderedResult)
    local rogues = e.stack
    if not rogues or not bloody:on(rogues) then return end
    bloody:mark(rogues, false)
    local target = if e.order == "melee" and obedient(rogues) then prey(e.battle, rogues, true) else nil
    if not target then return end
    ui:log(T.cutthroats.pursuit({unit = rogues.name}))
    rogues:strike(target)
    -- What this blow kills earns nothing.
    bloody:mark(rogues, false)
end

-- Demons who were held up on their way have not struck and stand apart from
-- their target.
local function rage(e: E.Ordered, _: E.OrderedResult)
    local demons, target = e.stack, e.target
    if e.order ~= "melee" or not demons or demons.creature ~= unit.dualHornedDemon or not demons.alive
        or not target or H.gap(demons, target) ~= 1 or demons.defense <= 0 then return end
    demons.attack += 3
    demons.defense -= 1
    ui:log(T.demonic_rage.raging({unit = demons.name}))
end

return table.freeze({
    depart = depart, ride = ride, ridden = ridden, pivot = pivot, slay = slay, pursue = pursue, rage = rage,
})
