--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("../api/numbers")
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

local function explanation(_e: E.WarfareText, r: E.WarfareTextResult)
    r.text = T.warfare.explanation()
end

local function skillName(e: E.Description, r: E.DescriptionResult)
    if e.kind == "skill" and e.rank == 0 and member(e.id) then r.text = T.warfare.skill() end
end

local function repairHint(e: E.Description, r: E.DescriptionResult)
    if e.kind == "skill" and e.rank ~= 0 and member(e.id) then r.text ..= "\n" .. T.field_repairs.hint() end
end

-- Repair the catapult first, then the ballista, cart and tent. The host
-- takes a fresh snapshot after each offer, including a declined repair.
local repairOrder = table.freeze({3, 0, 1, 2})

local function repairs(e: E.BattleReward, r: E.BattleRewardResult)
    if e.stage ~= "final" or e.winner < 0 or e.step >= #repairOrder or (e.human and not e.interactive) then return end
    local specialist = (e.ability == 0 and member(e.subject))
        or ((e.ability == 1 or e.ability == 4) and e.subject >= creature.catapult and e.subject <= creature.ammoCart)
    local points = e.siege + e.artillery + e.aid + (if specialist then 1 else 0)
    if points <= 0 then return end
    r.more = e.step + 1 < #repairOrder
    local slot = repairOrder[e.step + 1]
    local machine = e.machines[slot]
    if not machine.lost or machine.cost < 0 then return end
    local fee = G.measure("cost", machine.cost, {rank = points})
    if fee > e.wallet.resources[gold] then return end
    r.equip = true
    r.slot = slot
    r.time = G.measure("duration", 200, {rank = points, high = 1000000})
    r.payment.change[gold] = -fee
    if e.interactive then
        r.offer = "question"
        r.prompt = T.field_repairs.offer({
            gold = fee, hero = e.hero, machine = G.name("unit", machine.unit), movement = r.time,
        })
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

local function artilleryHint(e: E.Description, r: E.DescriptionResult)
    if e.kind == "artifact" and e.id == C.item.ballista then r.text = T.opening_artillery.hint() end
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
        battle:log(T.opening_artillery.shot())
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

local function volleyBattle(e: E.BattleWeighed, r: E.BattleWeighedResult)
    if equipped(e.hero) > 0 then r.tactical = true end
end

return table.freeze({
    warfare = warfare,
    offer = offer,
    explanation = explanation,
    skillName = skillName,
    repairHint = repairHint,
    repairs = repairs,
        discard = discard,
    artilleryHint = artilleryHint,
    volley = volley,
    volleyBattle = volleyBattle,
})
