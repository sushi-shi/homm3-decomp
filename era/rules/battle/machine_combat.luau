--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local M = require("./machine_profiles")
local N = require("../api/numbers")

local function stack(e: E.MachineStack, r: E.MachineStackResult)
    if e.away or not M.handles() then return end
    if e.phase == "profile" then
        -- Slow applies once after the volley. A field catapult casts for each shot.
        r.report = if e.machine == "ballista" then "volley" else "shot"
    end
    if e.phase == "armor" then
        local ignored = math.modf(r.value * r.penetration / 100)
        r.value -= ignored
        return
    elseif e.phase == "damage" then
        -- An extra attack outside the machine's own order gets no bonus.
        if (e.estimate or e.shot) and r.damagePercent > 100 then
            local bonus = math.max(0, (r.damagePercent - 100) * e.base // 100)
            r.value = N.bounded(r.value + bonus)
        end
        return
    end
    local field = G.enabled("field_artillery")
    if e.origin == "equipment" and e.wild and e.machine ~= "catapult" and G.enabled("machine_stock") then
        r.count = 1
    end
    if not field and not G.enabled("machine_upgrades") then return end
    if e.machine == "catapult" then
        if e.fortified or (e.origin == "field" and e.bank) then return end
        -- Existing formations keep their troops and original casualty limit.
        -- A fresh formation uses the hero's Ballistics.
        if e.amount == 0 then
            if e.skill == 0 then return end
            r.count = if field then e.skill else 1
            r.full = r.count
        end
        r.low = 5
        r.high = if field then math.clamp(10 + e.attack + e.defense, 5, 1000) else 200
        r.shots = M.ammunition(e.skill)
        if field and e.trained and e.enhanced then
            r.noRange = true
            r.penetration = 50
        end
    elseif G.enabled("machine_upgrades") then
        if e.machine == "ballista" then
            r.damagePercent = math.min(20000, M.efficiency(e.skill, e.owned))
        end
        if e.machine == "cart" then r.mana = math.clamp(e.owned, 0, 1000) end
    else
        return
    end
    r.health = math.clamp(M.health(e.machine, e.owned, e.level, e.skill), 0, 1000000)
end

local function critical(e: E.MachineHit, r: E.MachineHitResult)
    if e.fortified or e.machine ~= "catapult" or e.targets < 2 then return end
    -- The original one-in-200 die has steps of 50 basis points.
    local chance = G.measure("chance", math.min(e.count * 50, 10000), {level = e.level})
    if chance > 0 and G.roll(1, 200) * 50 <= chance then
        -- Add one creature's health to the same blow so shields still apply.
        r.damage = N.bounded(r.damage + math.max(0, e.health))
        r.cue.message = T.field_artillery.critical()
        r.cue.effect = 82
        r.cue.delay = 100
    end
end

local function aftermath(e: E.MachineDone, r: E.MachineDoneResult)
    if e.machine == "catapult" then
        r.cast.spell = C.spell.fireball
        r.cast.rank = e.skill
        r.cast.power = 3
    elseif e.machine == "ballista" and e.skill > 0 and e.speed > 1 then
        r.speed = math.max(1, e.speed - e.skill)
        r.cue.message = if e.count == 1 then T.machine_upgrades.slowOne({unit = G.name("unit", e.unit)})
            else T.machine_upgrades.slowMany({units = G.name("units", e.unit)})
        r.cue.sound = "muckmire.wav"
        r.cue.effect = C.effect.muckAndMire
        r.cue.delay = 100
    end
end

-- Resolve the entire tent stack at the start of its turn. The combat
-- manager keeps this roll through target inspection and hero spellcasting.
local function treatment(e: E.BattleAction, r: E.BattleActionResult)
    if e.actor.unit ~= C.creature.firstAidTent or e.actor.count <= 0 or e.battle.placement or not M.handles() then return end
    local stocked = G.enabled("machine_stock")
    if e.stage == "order" and e.order == "melee" and stocked then r.command = "cancel" end
    if e.stage ~= "turn" then return end
    local aid, count = e.aid, e.actor.count
    local rank = aid.skill
    local fixed, low, high, roll = 0, 0, 0, 0
    if G.enabled("machine_upgrades") and aid.owned > 0 then
        local power = (rank + 1) * M.efficiency(rank, aid.owned) // 4
        fixed += power + (count - 1) * power // 10
    end
    if G.enabled("field_artillery") and aid.wounded then
        fixed += count * math.max(0, aid.defense)
        low += count * (rank + 1)
        high += 25 * count * (rank + 1)
        -- Sample large stacks the same way regular attacks estimate damage.
        local sample = math.min(count, 10)
        local sum = 0
        for _ = 1, sample do sum += G.roll(1, 25) end
        roll += count * (rank + 1) * sum // sample
    end
    if stocked then
        local bonus = if aid.specialist then G.measure("power", 0, {
            of = "machine_stock", level = aid.level, high = N.maximum - 100,
        }) else 0
        local least = math.max(1, N.bounded(count * (rank + 1 + bonus)))
        local most = math.max(least, N.bounded(count * ((rank + 1) * 25 + bonus)))
        low += least
        high += most
        roll += G.roll(least, most)
    end
    if fixed == 0 and roll == 0 then return end
    r.prepare = true
    local care, base = r.treatment, e.treatment
    care.power = N.bounded(base.power + fixed + roll)
    care.low = N.bounded(base.low + fixed + low)
    care.high = N.bounded(base.high + fixed + high)
    care.reroll = base.reroll
    care.machines = stocked or base.machines
end

local function range(low: number, high: number): string
    return if low == high then tostring(low) else tostring(low) .. "-" .. tostring(high)
end

local function healing(e: E.TentNote, r: E.TentNoteResult)
    if not M.handles() then return end
    if e.choose then
        -- Greatest loss wins. Formation order breaks ties.
        local most = 0
        for i = 0, #e.patients - 1 do
            local patient = e.patients[i]
            if patient.loss > most then
                most = patient.loss
                r.target = i
            end
        end
        return
    end
    r.text = T.machine_stock.healing({health = range(e.low, e.high), count = range(e.few, e.many)})
end

return table.freeze({stack = stack, critical = critical, aftermath = aftermath, treatment = treatment, healing = healing})
