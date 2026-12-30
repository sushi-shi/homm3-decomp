--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Combat = require("../api/combat")
local N = require("../api/numbers")
local State = require("../api/state")
local H = require("../api/hex")
local W = require("../api/world")
local skill, creature, gold = C.skill, C.creature, C.resource.gold
local proficiencies = table.freeze({skill.ballistics, skill.artillery, skill.firstAid})

local function member(id: number): boolean
    return table.find(proficiencies, id) ~= nil
end

local function warfare(e: E.Warfare, r: E.WarfareResult)
    if e.change == "members" then
        for i, id in ipairs(proficiencies) do r.members[i - 1] = id end
        r.representative = skill.artillery
        r.prompt = T.warfare.explanation()
        return
    end
    r.level = if e.change == "set" then e.level else math.max(e.mastery[0], e.mastery[1], e.mastery[2])
    local icon = if member(e.current) then e.current else skill.artillery
    if e.change == "choose" and member(e.skill) then
        icon = e.skill
    elseif e.change == "cycle" then
        icon = if icon == skill.artillery then skill.firstAid
            elseif icon == skill.firstAid then skill.ballistics else skill.artillery
    end
    r.representative = if r.level > 0 then icon else -1
end

local function offer(e: E.HeroLevel, r: E.HeroLevelResult)
    if e.phase ~= "enter" then return end
    r.action = "warfare"
    if member(e.representative) then
        r.representative = e.representative
        return
    end
    r.representative = skill.artillery
    if e.forbidden[skill.artillery] then
        for _, id in ipairs(proficiencies) do
            if not e.forbidden[id] then
                r.representative = id
                break
            end
        end
    end
end

local function skillName(_: E.Configuring, _r: E.ConfiguringResult)
    for id = 0, 27 do
        local skill = if member(id) then W.game:skill(id) else nil
        if skill then skill.name = T.warfare.skill() end
    end
end

local function repairHint(_: E.Configuring, _r: E.ConfiguringResult)
    for id = 0, 27 do
        local skill = if member(id) then W.game:skill(id) else nil
        if not skill then continue end
        for rank = 1, 3 do skill:setText(rank, skill:text(rank) .. "\n" .. T.field_repairs.hint()) end
    end
end

-- Repair the catapult first, then the ballista, cart and tent.
type Machine = {unit: number, item: number}
local repairOrder: {Machine} = {
    {unit = creature.catapult, item = C.item.catapult}, {unit = creature.ballista, item = C.item.ballista},
    {unit = creature.ammoCart, item = C.item.ammoCart}, {unit = creature.firstAidTent, item = C.item.firstAidTent},
}
-- The machines that a hero took into the fight, a bit for each of that order.
local brought = State.hero("field_repairs.brought")

local function inspectMachines(e: E.HeroFights, _: E.HeroFightsResult)
    local hero, mask = e.hero, 0
    if hero.guest then return end
    for i, machine in ipairs(repairOrder) do
        if hero:wears(machine.item) then mask = bit32.bor(mask, bit32.lshift(1, i)) end
    end
    brought:set(hero, mask)
end

local function repairs(e: E.HeroFought, _: E.HeroFoughtResult)
    local hero = e.hero
    if hero.guest then return end
    local mask = brought:get(hero)
    brought:set(hero, 0)
    local player = hero.owner
    if not e.won or not player or (player.human and not player.present) then return end
    local kind, subject = hero.specialty, hero.specialtySubject
    local specialist = (kind == 0 and member(subject))
        or ((kind == 1 or kind == 4) and subject >= creature.catapult and subject <= creature.ammoCart)
    local points = if specialist then 1 else 0
    for _, id in ipairs(proficiencies) do points += hero:skill(id) end
    if points == 0 then return end
    for i, machine in ipairs(repairOrder) do
        local kept = W.game:machine(machine.unit)
        if not kept or not bit32.btest(mask, bit32.lshift(1, i)) or hero:wears(machine.item) then continue end
        local fee = G.measure("cost", kept:cost(gold), {rank = points})
        if fee > player:resource(gold) or not hero:canWear(machine.item) then continue end
        local time = G.measure("duration", 200, {rank = points, high = 1000000})
        if player.human and not player:ask(T.field_repairs.offer({
            gold = fee, hero = hero.name, machine = kept.name, movement = time,
        }), {C.picture.creature, machine.unit, C.picture.gold, -fee}) then continue end
        if player:take(gold, fee) and hero:equip(machine.item) then hero.movement = math.max(0, hero.movement - time) end
    end
end

local function discard(e: E.HeroCommand, r: E.HeroCommandResult)
    if e.view ~= "hero" or e.control ~= "artifact" or not e.down or e.right or not e.ctrl or e.shift or e.alt then return end
    local artifact = e.artifact
    if e.owner < 0 or e.viewer ~= e.owner or artifact.packed or artifact.machines <= 0 then return end
    if e.phase ~= "start" and e.phase ~= "accept" then return end
    -- The clicked installed item is independent of the object on the cursor.
    r.use.slot = e.slot
    r.use.gain = "discard"
    r.use.amount = artifact.machines
    if e.phase == "start" then
        r.action = "confirm"
        r.prompt = T.machine_capture.discard({item = G.name("artifact", artifact.item), quantity = artifact.machines})
    else
        r.action = "consumeItem"
    end
end

local function artilleryHint(_: E.Configuring, _r: E.ConfiguringResult)
    local ballista = W.game:artifact(C.item.ballista)
    if ballista then ballista.description = T.opening_artillery.hint() end
end

-- One equipped Ballista fires before the first turn, at the most valuable
-- casualties. Break ties by distance and then by formation order. Keep the
-- high and low parts exact even for a very large army.
local function open(battle: W.Battle, gun: W.Stack, rank: number)
    local power = rank * 100
    local best: W.Stack? = nil
    local high, low, distance = -1, 0, 0
    for _, target in ipairs(battle:stacks(1 - gun.side)) do
        if not target.alive or target.control == gun.side or target:is(C.trait.machine) then continue end
        local unit = W.game:creature(target.creature)
        local value = if unit then unit.fightValue else 0
        if value <= 0 then continue end
        local losses = math.min(target.count, (gun:forecast(target, 1, power, true) + target.wound) // target.health)
        if losses <= 0 then continue end
        local upper, lower = N.divideProduct(losses, value, 65536, 0)
        local range = H.distance(gun.hex, target.hex)
        if upper > high or (upper == high and (lower > low or (lower == low and range < distance))) then
            best, high, low, distance = target, upper, lower, range
        end
    end
    if best then
        W.ui:log(T.opening_artillery.shot())
        gun:volley(best, 1, power)
    end
end

local function equipped(hero: W.Hero?): number
    return if hero and hero:wears(C.item.ballista) then hero:skill(skill.artillery) else 0
end

local function volley(e: E.BattleStarted, _: E.BattleStartedResult)
    for side = 0, 1 do
        local rank = equipped(e.battle:hero(side))
        if rank == 0 then continue end
        for _, gun in ipairs(e.battle:stacks(side)) do
            if gun.creature == creature.ballista and gun.slot == 0 then
                if gun.control == side and gun.armed then open(e.battle, gun, rank) end
                break
            end
        end
    end
end

local volleyBattle = Combat.played(function(hero: W.Hero?, _: W.Army): boolean return equipped(hero) > 0 end)

return table.freeze({
    warfare = warfare,
    offer = offer,
    skillName = skillName,
    repairHint = repairHint,
    inspectMachines = inspectMachines, repairs = repairs,
        discard = discard,
    artilleryHint = artilleryHint,
    volley = volley,
    volleyBattle = volleyBattle,
})
