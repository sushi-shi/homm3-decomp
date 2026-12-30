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
local proficiencies = table.freeze({skill.siegeBallistics, skill.battlefieldBallistics, skill.firstAid})

local function member(id: number): boolean
    return table.find(proficiencies, id) ~= nil
end

-- The picture that stands for all three shows the others at a click, and the
-- owner of the hero can pick another. The right button only explains.
local function choose(e: E.Clicked, r: E.ClickedResult)
    local ui, hero = W.ui, e.hero
    if not hero or not member(e.slot) or ui.held >= C.item.first then return end
    r.handled = true
    local pictures: {number} = {}
    for _, id in ipairs(proficiencies) do
        table.insert(pictures, C.picture.secondarySkill)
        table.insert(pictures, 3 * (id + 1) + math.clamp(hero:skill(id), 1, 3) - 1)
    end
    if e.right then
        ui:popup(T.warfare.explanation(), pictures)
    elseif hero.owner == e.player then
        local picked = ui:choose(T.warfare.explanation(), pictures, true)
        if picked then hero:showSkill(proficiencies[picked]) end
    end
end

-- The one of the three that a level offers to a hero without any.
local function offer(_: E.HeroNumber, r: E.HeroNumberResult)
    if member(r.value) then return end
    for _, id in ipairs({skill.battlefieldBallistics, skill.siegeBallistics, skill.firstAid}) do
        local kind = W.game:skill(id)
        if kind and not kind.banned then
            r.value = id
            return
        end
    end
    r.value = skill.battlefieldBallistics
end

local function skillName(_: E.Configuring, _r: E.ConfiguringResult)
    for id = skill.first, skill.last do
        local skill = if member(id) then W.game:skill(id) else nil
        if skill then skill.name = T.warfare.skill() end
    end
end

local function repairHint(_: E.Configuring, _r: E.ConfiguringResult)
    for id = skill.first, skill.last do
        local skill = if member(id) then W.game:skill(id) else nil
        if not skill then continue end
        for rank = C.mastery.basic, C.mastery.expert do skill:setText(rank, skill:text(rank) .. "\n" .. T.field_repairs.hint()) end
    end
end

-- Repair the catapult first, then the ballista, cart and tent.
type Machine = {unit: C.Creature, item: C.Item}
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
    local specialist = (kind == C.specialty.secondarySkill and member(subject))
        or ((kind == C.specialty.creature or kind == C.specialty.creatureUniversal) and subject >= creature.catapult and subject <= creature.ammoCart)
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
        }), {C.picture.monster, machine.unit, C.picture.gold, fee}) then continue end
        if player:take(gold, fee) and hero:equip(machine.item) then hero.movement = math.max(0, hero.movement - time) end
        W.ui:refresh()
    end
end

local function artilleryHint(_: E.Configuring, _r: E.ConfiguringResult)
    local ballista = W.game:artifact(C.item.ballista)
    if ballista then ballista.description = T.opening_artillery.hint() end
end

-- One equipped Ballista fires before the first turn, at the most valuable
-- casualties. Break ties by distance and then by formation order. Keep the
-- high and low parts exact even for a very large army.
local function open(battle: W.Battle, gun: W.Stack, rank: C.Mastery)
    local power = rank * 100
    local best: W.Stack? = nil
    local high: C.Amount, low: C.Amount, distance: C.Amount = -1, 0, 0
    for _, target in ipairs(battle:stacks(1 - gun.side)) do
        if not target.alive or target.control == gun.side or target:is(C.trait.siegeWeapon) then continue end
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

local function equipped(hero: W.Hero?): C.Mastery
    return if hero and hero:wears(C.item.ballista) then hero:skill(skill.battlefieldBallistics) else C.mastery.none
end

local function volley(e: E.BattleStarted, _: E.BattleStartedResult)
    for side = C.side.attacker, C.side.defender do
        local rank = equipped(e.battle:hero(side))
        if rank == C.mastery.none then continue end
        for _, gun in ipairs(e.battle:stacks(side)) do
            if gun.creature == creature.ballista and gun.slot == C.row.none then
                if gun.control == side and gun.armed then open(e.battle, gun, rank) end
                break
            end
        end
    end
end

local volleyBattle = Combat.played(function(hero: W.Hero?, _: W.Army): boolean return equipped(hero) > C.mastery.none end)

return table.freeze({
    choose = choose,
    offer = offer,
    skillName = skillName,
    repairHint = repairHint,
    inspectMachines = inspectMachines, repairs = repairs,
    artilleryHint = artilleryHint,
    volley = volley,
    volleyBattle = volleyBattle,
})
