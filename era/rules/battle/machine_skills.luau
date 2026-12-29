--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local skill, creature, gold = C.skill, C.creature, C.resource.gold
local proficiencies = table.freeze({skill.ballistics, skill.artillery, skill.firstAid})

local function member(id: number): boolean
    return table.find(proficiencies, id) ~= nil
end

local function warfare(e: E.Warfare, r: E.WarfareResult)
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
})
