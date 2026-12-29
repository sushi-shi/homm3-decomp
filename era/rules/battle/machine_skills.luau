--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("./battle_numbers")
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

local function capture(_e: E.Scenario, r: E.ScenarioResult)
    r.captureMachines = true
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

-- The deployment rule grants the shot. Use one equipped machine even if
-- another Ballista is present among the hero's seven troop stacks.
local function volley(e: E.GrantedOrder, r: E.GrantedOrderResult)
    if not e.opening or e.ability ~= "shot" or e.actor.unit ~= creature.ballista then return end
    if e.stage == "prepare" then
        if not e.equipment or e.skills[skill.artillery] == 0 then
            r.decision = "cancel"
            return
        end
        r.decision = "aim"
        r.multiplier = e.skills[skill.artillery]
        return
    end

    -- Maximize fight value lost. Break ties by distance and then formation
    -- order. Keep the high and low parts exact even for a very large army.
    local best, high, low, distance = -1, -1, 0, 0
    for i = 0, #e.targets - 1 do
        local target = e.targets[i]
        local stack = target.stack
        if stack.generation == 0 or stack.health <= 0 or target.value <= 0 then continue end
        local losses = math.min(stack.count, (target.damage + stack.wound) // stack.health)
        if losses <= 0 then continue end
        local upper, lower = N.divideProduct(losses, target.value, 65536, 0)
        if upper > high or (upper == high and (lower > low or (lower == low and target.distance < distance))) then
            best, high, low, distance = i, upper, lower, target.distance
        end
    end
    if best < 0 then
        r.decision = "cancel"
        return
    end
    r.decision = "choose"
    r.target = best
    r.notice = T.opening_artillery.shot()
end

return table.freeze({
    warfare = warfare,
    offer = offer,
    explanation = explanation,
    skillName = skillName,
    repairHint = repairHint,
    repairs = repairs,
    capture = capture,
    discard = discard,
    artilleryHint = artilleryHint,
    volley = volley,
})
