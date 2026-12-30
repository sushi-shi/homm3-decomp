--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local M = require("./machine_profiles")
local Combat = require("../api/combat")
local State = require("../api/state")
local N = require("../api/numbers")
local W = require("../api/world")

type Machine = M.Machine
-- The rear hexes of each side. A Catapult in the open stands between them.
local places: {[Machine]: {C.Hex}} = {
    ballista = {51, 67}, tent = {153, 169}, cart = {18, 32}, catapult = {119, 135},
}
local order: {Machine} = {"ballista", "tent", "cart"}

local mana = State.side("machine_combat.mana")
-- How many of the hero's own came along, per machine.
local brought: {[Machine]: State.Saved<number>} = {
    ballista = State.side("machine_combat.ballista"),
    cart = State.side("machine_combat.cart"),
    tent = State.side("machine_combat.tent"),
}

local function find(battle: W.Battle, side: number, machine: Machine): W.Stack?
    for _, stack in ipairs(battle:stacks(side)) do
        if stack.creature == M.creatures[machine] and stack.slot == C.row.none then return stack end
    end
    return nil
end

local function rank(hero: W.Hero, machine: Machine): number
    return hero:skill(M.proficiency[machine])
end

-- A hero brings a Catapult to a battle in the open. One among the troops
-- is used before a new one takes a place.
local function battery(battle: W.Battle, side: number, hero: W.Hero)
    local field, skill = G.enabled("field_artillery"), rank(hero, "catapult")
    if battle.fort > C.fort.none or not battle.machines or M.absent(hero, "catapult") then return end
    local gun: W.Stack? = nil
    for _, stack in ipairs(battle:stacks(side)) do
        if stack.creature == C.creature.catapult and stack.alive then
            gun = stack
            break
        end
    end
    if not gun then
        if skill == 0 then return end
        gun = battle:summon(side, C.creature.catapult, if field then skill else 1, places.catapult[side + 1])
    end
    if not gun then return end
    gun.minDamage = 5
    gun.maxDamage = if field then math.clamp(10 + hero:rawPrimary(C.primary.attack) + hero:rawPrimary(C.primary.defense), 5, 1000) else 200
    gun.shots = M.ammunition(skill)
end

-- A leader of wild creatures comes with one machine of each kind.
local function supply(battle: W.Battle, side: number)
    if not battle.machines then return end
    for _, machine in ipairs(order) do
        if not (machine == "ballista" and battle.fort > C.fort.none and side == C.side.defender) and not find(battle, side, machine) then
            battle:summon(side, M.creatures[machine], 1, places[machine][side + 1])
        end
    end
end

-- Only the equipped copy counts against the guards of a bank and in a
-- Pyramid. The others are neither used nor lost there.
local function single(battle: W.Battle): boolean
    local place = battle.place
    return battle.surrounded or (place ~= nil and place.site == C.object.pyramid)
end

-- All copies of a machine stand together.
local function crowd(battle: W.Battle, side: number, hero: W.Hero, wild: boolean)
    local health = 0
    if wild then
        for _, stack in ipairs(battle:stacks(side)) do
            if stack.alive and not stack:is(C.trait.siegeWeapon) then health += stack.count * stack.health end
        end
    end
    for _, machine in ipairs(order) do
        local gun, own = find(battle, side, machine), brought[machine]
        if not gun or not gun.alive then continue end
        local extra = if wild then math.max(1, health // 750) else math.max(0, own:get(side) - 1)
        if extra == 0 or (not wild and own:get(side) == 0) then continue end
        gun.initial = math.min(N.maximum // gun.health, gun.initial + extra)
        gun.count = math.min(gun.initial, gun.count + extra)
    end
end

local function deploy(e: E.BattleSetup, _: E.BattleSetupResult)
    local battle = e.battle
    local field, upgrades, stock = G.enabled("field_artillery"), G.enabled("machine_upgrades"), G.enabled("machine_stock")
    for side = C.side.attacker, C.side.defender do
        local hero = battle:hero(side)
        if not hero then continue end
        mana:set(side, hero.mana)
        local wild = side == C.side.defender and not battle:player(side)
        local stocked = stock and not single(battle)
        for _, machine in ipairs(order) do
            local gun = find(battle, side, machine)
            if gun and M.absent(hero, machine) then
                gun:dismiss()
                gun = nil
            end
            brought[machine]:set(side, if gun and stocked and not wild then hero:machines(M.creatures[machine]) else 0)
        end
        if wild and stock then supply(battle, side) end
        if field or upgrades then battery(battle, side, hero) end
        if stocked then crowd(battle, side, hero, wild) end
        if not field and not upgrades then continue end
        for _, gun in ipairs(battle:stacks(side)) do
            local machine = M.kinds[gun.creature]
            if not machine or not gun.alive or (machine == "catapult" and battle.fort > C.fort.none)
                or (gun.slot > C.row.none and not upgrades and (machine ~= "catapult" or not battle.machines)) then continue end
            gun.health = math.clamp(M.health(machine, M.level(hero, machine), hero.level, rank(hero, machine)), 1, 1000000)
        end
    end
end

-- The Ammo Cart returns mana from the second round on, first by its level
-- and then by the number of carts. Never above the mana at the start.
local function refresh(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle = e.battle
    if battle.round < 2 then return end
    for side = C.side.attacker, C.side.defender do
        local hero = battle:hero(side)
        if not hero then continue end
        if G.enabled("machine_upgrades") then
            for _, cart in ipairs(battle:stacks(side)) do
                if cart.creature ~= C.creature.ammoCart or not cart.alive then continue end
                local missing = math.min(mana:get(side), hero.maxMana) - hero.mana
                if missing <= 0 then continue end
                hero.mana += math.min(math.clamp(M.level(hero, "cart"), 0, 1000), missing)
                W.ui:sound("MagChFil.wav")
                cart:show(C.effect.magicChannelSpew)
            end
        end
        local cart = find(battle, side, "cart")
        if cart and cart.alive and G.enabled("machine_stock") and not single(battle) then
            hero.mana += math.clamp(mana:get(side) - hero.mana, 0, cart.count)
        end
    end
end

-- A hero keeps the surviving machines, never more than came along. A
-- defeated hero has them until the loot is taken, one after a retreat.
local function settle(e: E.BattleEnded, _: E.BattleEndedResult)
    if not G.enabled("machine_stock") then return end
    local battle, winner = e.battle, e.winner
    local captor = G.enabled("machine_capture") and winner >= C.side.attacker and battle:hero(winner) ~= nil
    for side = C.side.attacker, C.side.defender do
        local hero = battle:hero(side)
        if not hero then continue end
        for _, machine in ipairs(order) do
            local start = brought[machine]:get(side)
            if start == 0 then continue end
            local gun = find(battle, side, machine)
            local left = if gun and gun.alive then math.min(gun.count, start) else 0
            if side ~= winner and not e.surrender then
                if e.retreat then left = math.min(1, left) elseif not captor then left = 0 end
            end
            hero:setMachines(M.creatures[machine], left)
        end
    end
end

-- The winner takes the machines that survived, as many as there is room for,
-- and keeps the level of the own workshop.
local items: {[Machine]: number} = {ballista = C.item.ballista, tent = C.item.firstAidTent, cart = C.item.ammoCart}
local function capture(e: E.Looting, r: E.LootingResult)
    local winner, loser, shown = e.winner, e.loser, 0
    for _, machine in ipairs(order) do
        local unit = M.creatures[machine]
        local held, left = winner:machines(unit), loser:machines(unit)
        local take = math.min(left, W.game.rules.machines - held)
        if take <= 0 or not winner:setMachines(unit, held + take) then continue end
        loser:setMachines(unit, left - take)
        r.trophies[shown] = items[machine]
        shown += 1
    end
end

-- The computer gives the larger army all the equipment.
local function share(e: E.HeroesMeet, _: E.HeroesMeetResult)
    local hero, other = e.hero, e.other
    if e.human or not G.enabled("machine_stock") or not hero or not other or hero.owner ~= other.owner then return end
    local difference: C.Amount = 0
    local mine, theirs = hero.army, other.army
    if not mine or not theirs then return end
    for _, troop in ipairs(mine.troops) do difference += troop.count end
    for _, troop in ipairs(theirs.troops) do difference -= troop.count end
    local from, to = hero, other
    if difference > 0 then from, to = other, hero end
    for _, machine in ipairs(order) do
        local unit = M.creatures[machine]
        local count = from:machines(unit)
        if count > 0 and to:setMachines(unit, to:machines(unit) + count) then from:setMachines(unit, 0) end
    end
end

-- A click beside the patients does not send the tent into a fight.
local function hold(e: E.Ordering, r: E.OrderingResult)
    local tent = e.stack
    if tent and tent.creature == C.creature.firstAidTent and e.order == "melee" and G.enabled("machine_stock") then
        r.cancel = true
    end
end

-- A better Ballista does more damage in its own turn and in a forecast.
-- One more shot at another time gets nothing.
local function power(e: E.Damaging, r: E.DamagingResult)
    local gun = e.source
    if not e.ranged or not gun or gun.creature ~= C.creature.ballista or not G.enabled("machine_upgrades") then return end
    if not e.estimate and e.battle.active ~= gun then return end
    local hero = gun.hero
    if not hero then return end
    local percent = math.min(20000, M.efficiency(rank(hero, "ballista"), M.level(hero, "ballista")))
    if percent > 100 then r.amount = N.bounded(r.amount + (percent - 100) * e.base // 100) end
end

-- With stack experience and the enhanced creatures, a Catapult in the open
-- reaches the whole field and half of the defense does not count.
local training = {"stack_experience", "battle_training", "basic_ranks", "elite_training", "banner_orders", "army_training"}
local function trained(): boolean
    for _, feature in ipairs(training) do
        if G.enabled(feature) then return true end
    end
    return false
end

local function siegecraft(e: E.StackNumber, r: E.StackNumberResult)
    local gun = if e.number == "defense" then e.other elseif e.number == "range" then e.stack else nil
    if not gun or gun.creature ~= C.creature.catapult or e.battle.fort > C.fort.none or not e.battle.machines or not G.enabled("field_artillery")
        or not G.enabled("enhanced_monsters") or not trained() then return end
    if e.number == "range" then
        r.value = 100
    else
        local ignored = math.modf(r.value * 50 / 100)
        r.value -= ignored
    end
end

-- A Catapult in the open can crush one more creature. Its health joins the
-- same blow, so shields still apply.
local function critical(e: E.Damaging, r: E.DamagingResult)
    local gun, target = e.source, e.target
    if e.estimate or not e.ranged or not gun or gun.creature ~= C.creature.catapult then return end
    local hero = gun.hero
    if not hero or e.battle.fort > C.fort.none or target.count < 2 then return end
    -- The original one-in-200 die has steps of 50 basis points.
    local chance = G.measure("chance", math.min(gun.count * 50, 10000), {level = hero.level})
    if chance > 0 and G.roll(1, 200) * 50 <= chance then
        r.amount = N.bounded(r.amount + target.health)
        W.ui:log(T.field_artillery.critical())
        target:show(C.effect.poof)
    end
end

-- Every shot of a Catapult in the open sets its target on fire.
local function ignite(e: E.Attacked, _: E.AttackedResult)
    local gun, target = e.source, e.target
    if not e.ranged or gun.creature ~= C.creature.catapult or not gun.alive or not target.alive then return end
    local hero = gun.hero
    if hero and e.battle.fort == C.fort.none then
        gun:cast(C.spell.spontaneousCombustion, target.hex, hero:skill(C.skill.siegeBallistics), 3)
    end
end

-- A Ballista slows its target once, when the whole volley is over.
local function slow(e: E.Ordered, _: E.OrderedResult)
    local gun, target = e.stack, e.target
    if e.order ~= "shoot" or not gun or gun.creature ~= C.creature.ballista or not gun.alive then return end
    local hero = gun.hero
    if not hero or not target or not target.alive then return end
    local rank, speed = hero:skill(C.skill.battlefieldBallistics), target.speed
    if rank == C.mastery.none or speed <= 1 then return end
    target.speed = math.max(1, speed - rank)
    W.ui:log(if target.count == 1 then T.machine_upgrades.slowOne({unit = G.name("unit", target.creature)})
        else T.machine_upgrades.slowMany({units = G.name("units", target.creature)}))
    W.ui:sound("muckmire.wav")
    target:show(C.effect.muckAndMire)
end

-- The whole tent stack rolls its treatment when its turn comes. The same
-- roll serves the cursor, the choice of a patient and the cure.
type Care = {power: State.Saved<W.Stack>, low: State.Saved<W.Stack>, high: State.Saved<W.Stack>}
local care: Care = {
    power = State.stack("machine_combat.power"),
    low = State.stack("machine_combat.low"),
    high = State.stack("machine_combat.high"),
}

local function wounded(battle: W.Battle, side: number): boolean
    for _, stack in ipairs(battle:stacks(side)) do
        if stack.alive and (stack.initial > stack.count or stack.wound > 0) then return true end
    end
    return false
end

local function prepare(e: E.StackTurn, _: E.StackTurnResult)
    local tent = e.stack
    if tent.creature ~= C.creature.firstAidTent or not tent.alive then return end
    local stocked = G.enabled("machine_stock")
    local hero, count = tent.hero, tent.count
    local skill = if hero then rank(hero, "tent") else 0
    local fixed, low, high, roll = 0, 0, 0, 0
    if G.enabled("machine_upgrades") and hero then
        local power = (skill + 1) * M.efficiency(skill, M.level(hero, "tent")) // 4
        fixed += power + (count - 1) * power // 10
    end
    if G.enabled("field_artillery") and wounded(e.battle, tent.control) then
        fixed += count * (if hero then math.max(0, hero:primary(C.primary.defense)) else 0)
        low += count * (skill + 1)
        high += 25 * count * (skill + 1)
        -- Sample large stacks the same way regular attacks estimate damage.
        local sample = math.min(count, 10)
        local sum = 0
        for _ = 1, sample do sum += G.roll(1, 25) end
        roll += count * (skill + 1) * sum // sample
    end
    if stocked then
        local specialist = hero ~= nil and hero.specialty == C.specialty.secondarySkill and hero.specialtySubject == C.skill.firstAid
        local bonus = if hero and specialist then G.measure("power", 0, {
            of = "machine_stock", level = hero.level, high = N.maximum - 100,
        }) else 0
        local least = math.max(1, N.bounded(count * (skill + 1 + bonus)))
        local most = math.max(least, N.bounded(count * ((skill + 1) * 25 + bonus)))
        low += least
        high += most
        roll += G.roll(least, most)
    end
    care.power:set(tent, N.bounded(fixed + roll))
    care.low:set(tent, N.bounded(fixed + low))
    care.high:set(tent, N.bounded(fixed + high))
end

local function range(low: number, high: number): string
    return if low == high then tostring(low) else tostring(low) .. "-" .. tostring(high)
end

-- What a stack of soldiers or machines has lost, the fallen included.
local function lost(patient: W.Stack): number
    return N.bounded(math.max(0, patient.initial - patient.count) * patient.health + patient.wound)
end

-- How many get up again when a tent heals this much.
local function revived(patient: W.Stack, health: number): number
    local count, hp, wound = patient.count, patient.health, patient.wound
    if health <= wound or count >= patient.initial then return 0 end
    return (math.min(count * hp - wound + health, patient.initial * hp) + hp - 1) // hp - count
end

local function treat(tent: W.Stack, patient: W.Stack, _computer: boolean): Combat.Offer?
    local power, loss = care.power:get(tent), lost(patient)
    if power == 0 or loss == 0 or patient.side ~= tent.control
        or (patient:is(C.trait.siegeWeapon) and not G.enabled("machine_stock")) then return nil end
    local low, high = math.min(care.low:get(tent), loss), math.min(care.high:get(tent), loss)
    return {
        hover = W.game:phrase(C.phrase.applyFirstAidToFormat, {patient.name}) .. " " .. T.machine_stock.healing({
            health = range(low, high), count = range(revived(patient, low), revived(patient, high)),
        }),
        value = loss,
        cursor = "heal",
        quiet = true,
        act = function(_battle: W.Battle)
            local healed = math.min(loss, power)
            local risen = revived(patient, healed)
            local wound = risen * patient.health + patient.wound - healed
            patient.count += risen
            patient.wound = wound
            care.power:set(tent, 0)
            W.ui:sound("Regener.wav")
            W.ui:log(W.game:phrase(C.phrase.firstAidHealFormat, {tent.name, patient.name, tostring(healed)}))
            patient:show(C.effect.regenerate)
        end,
    }
end

local healing = Combat.order({
    units = {C.creature.firstAidTent},
    target = "ally",
    anyone = true,
    weigh = treat,
    hint = function(_unit: number): string? return nil end,
})

return table.freeze({
    capture = capture,
    deploy = deploy, refresh = refresh, settle = settle, share = share,
    hold = hold, power = power, siegecraft = siegecraft,
    critical = critical, ignite = ignite, slow = slow,
    prepare = prepare, offer = healing.propose, cure = healing.perform,
})
