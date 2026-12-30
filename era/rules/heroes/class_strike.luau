--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local A = require("./class_traits")
local M = require("./class_machines")
local Magic = require("./class_magic")
local Hits = require("./class_hits")
local Growth = require("./officer_growth")
local Slayer = require("./career_crush")
local text = T.advanced_classes.battle
local cell = M.cell

local function write(edit: E.MemoryEdit, value: number)
    edit.write = true
    edit.value = value
end

-- Choose among the six neighbors. Mounted reinforcements, the Ballista
-- and the Tent also need the next hex in the same direction.
local function reinforce(board: E.BattleFormation, r: E.BattleArrival, unit: number, strength: number): boolean
    if not board.room then return false end
    local wide = (unit >= 66 and unit <= 69) or unit == 146 or unit == 147
    local choices: {number} = {}
    for i = 0, #board.spaces - 1 do
        local spot = board.spaces[i]
        choices[i] = if spot.hex >= 0 and spot.hex <= 186 and spot.open and (not wide or spot.wide) then 1 else 0
    end
    local index = A.weighted(choices, #board.spaces)
    if index < 0 then return false end
    local power = math.clamp(strength, 0, 2147483647 // 20)
    r.unit = unit
    r.count = 1
    r.hex = board.spaces[index].hex
    r.health = power * 10
    r.attack = power * (if M.machine(unit) then 10 else 5)
    r.defense = r.attack
    if not M.machine(unit) then
        r.damage = power * 20
        r.bonus = 20
    end
    return true
end

local function officerAction(e: E.BattleAction, r: E.BattleActionResult)
    if not e.options.commander or e.battle.placement or e.actor.side < 0 then return end
    local old = if e.actor.side == 1 then e.right else e.left
    local edits = if e.actor.side == 1 then r.right else r.left
    local o, support, hp = e.options.officer, r.support, e.actor.health
    if e.stage == "regroup" then
        write(edits[cell.shots], if o.path == 22 then o.kills // 50 + (if o.master then 2 else 1) else 0)
        write(edits[cell.machineCalled], 0)
        write(edits[cell.regenerated], 0)
        write(edits[cell.extraTurn], 0)
        if e.battle.round == 0 then
            write(edits[cell.summons], if o.path == 28 then o.kills // 10 + 3 else 0)
            write(edits[cell.machines], if o.path == 15 then o.kills // 40 + 1 else 0)
        end
        if o.path == 12 and e.actor.count > 0 then support.reload = 1 end
        if e.battle.round > 0 and old[cell.risen] == 0 and Hits.mastery(o, 8) and e.options.revivable and hp >= 4 then
            support.revive = hp // 4
            write(edits[cell.risen], 1)
            support.cue.message = text.commanderRises()
            support.cue.sound = "Resurect.wav"
        end
    elseif e.stage == "activate" and not e.battle.quick and e.actor.count > 0 then
        if e.options.heals and old[cell.regenerated] == 0 and e.actor.wound > 0 then
            local heal = if o.hero == C.hero.lordHaart then A.percent(hp, o.level // 2 + 5) + 20 else A.percent(hp, 5) + 50
            support.heal = math.min(e.actor.wound, heal)
            support.cue.effect = C.effect.cure
            support.cue.delay = 100
            support.cue.sound = "Cure.wav"
            support.cue.message = text.commanderHeals({health = support.heal})
            write(edits[cell.regenerated], 1)
        end
        if o.path == 15 and old[cell.machines] > 0 and old[cell.machineCalled] == 0
            and reinforce(e.options.formation, support.arrival, G.roll(146, 148), if o.master then 100 + o.kills else 0) then
            write(edits[cell.machines], old[cell.machines] - 1)
            write(edits[cell.machineCalled], 1)
        end
    end
end

local function action(e: E.BattleAction, r: E.BattleActionResult)
    officerAction(e, r)
    M.machineOrder(e, r)
end

local function weaken(r: E.StrikeChange, target: E.BattleActor, kind: number, cut: number, slow: number, floor: number)
    local t = target.stack
    if A.oneOf(kind, {0, 3, 4, 6}) then r.attack = -math.clamp(t.attack - 1, 0, cut) end
    if A.oneOf(kind, {1, 3, 5, 6}) then r.defense = -math.clamp(t.defense - 1, 0, cut) end
    if kind == 2 or kind >= 4 then r.speed = -math.clamp(t.speed - floor, 0, slow) end
    if r.attack ~= 0 or r.defense ~= 0 or r.speed ~= 0 then
        r.cue.message = text.weaken({target = target.name, attack = -r.attack, defense = -r.defense, speed = -r.speed})
        r.cue.sound = "DWRFDFND.wav"
        r.cue.effect = C.effect.disruptiveRayBurst
        r.cue.delay = 100
    end
end

local function fireBurst(e: E.BattleStrike, r: E.BattleStrikeResult, team: E.DamageTeam)
    local q = e.quote
    if q.spell == 0 or e.impact.source.hp == 0 or e.impact.target.hp == 0 then return end
    local upgrade = if A.enabled(A.SpellTrainer) then q.upgrade else 0
    local rate = Magic.share(Magic.spellLeader(team), q.spell, q.power, upgrade)
    local orbs = 0
    for i = 0, #team.leader.worn - 1 do
        if team.leader.worn[i] == 81 then orbs += 1 end
    end
    if orbs == 1 then rate += 25 end
    local extra = A.percent(A.percent(5 * team.power, rate), team.officer.traits[5]) - (if q.spell == 22 then 90 else 60)
    local power = A.amount(q.factor * 3 + math.clamp(extra, 0, 2147483647 // 2))
    if power > 0 then
        r.area.spell = q.spell
        r.area.quantity = power
        r.area.rank = 3
        r.area.hostile = true
    end
end

local function drain(e: E.BattleStrike, r: E.BattleStrikeResult)
    local a = e.impact.source.stack
    if e.drain == 0 or a.count <= 0 or a.health <= 0 then return end
    local gain = A.amount(math.max(0, a.initial - a.count) * a.health + a.wound, e.drain)
    if gain <= 0 then return end
    r.source.restore = gain
    local cue = r.source.cue
    cue.message = text.lifeDrain({source = e.impact.source.name, health = gain})
    cue.sound = "DRAINLIF.wav"
    cue.effect = C.effect.drainLife
    cue.delay = 100
end

-- A burst, life drain or counterattack can change either stack. Request
-- the next step so each effect starts with the latest battlefield state.
local club, burst, learn, answer, shaman, weapon, slayer, summonUndead = 0, 1, 2, 3, 4, 5, 6, 7

local function followShot(e: E.BattleStrike, r: E.BattleStrikeResult)
    local choices: {number} = {}
    for i = 0, #e.foes - 1 do
        local f = e.foes[i]
        if f.stack.count > 0 and f.stack.unit ~= C.creature.arrowTowers and not f.disabled then
            table.insert(choices, i)
        end
    end
    if #choices == 0 then return end
    local slot = choices[1 + G.roll(0, #choices - 1)]
    if e.foes[slot].stack.generation == e.impact.source.stack.generation then return end
    r.follow = "shot"
    r.followTarget = slot
end

local function strike(e: E.BattleStrike, r: E.BattleStrikeResult)
    local a, d = e.impact.source.stack, e.impact.target.stack
    if e.stage ~= "after" or a.side < 0 then return end
    local team = e.teams[a.side]
    local o = team.officer
    local old = if a.side == 1 then e.right else e.left
    local edits = if a.side == 1 then r.right else r.left
    local chief = Magic.officer(a.unit) and team.leader.hero >= 0
    local shot = e.impact.ranged
    if e.step == club then
        if not shot and e.impact.source.active and team.leader.hero >= 0 and d.count > 1
            and e.impact.target.living and not e.impact.target.acted then
            local h = Magic.spellLeader(team)
            if h.worn[10] and A.chance(if A.count(A.sets.Basilisk, h.worn) == 4 then 12 else 6) then
                r.target.endTurn = true
                r.target.clearAnswers = true
                r.target.cue.effect = C.effect.lightningDust
                r.target.cue.delay = 100
                r.target.cue.sound = "wood vs metal01l.wav"
            end
        end
        if not shot and chief and a.count > 0 and d.count > 0 and (o.path == 9 or o.inherited == 9) then
            r.quote = if o.master then 22 else 21
            r.resume = burst
        else
            r.resume = if chief then learn else answer
        end
    elseif e.step == burst then
        fireBurst(e, r, team)
        r.resume = learn
    elseif e.step == learn then
        -- A capped Fire Mage may still have an unclaimed promotion.
        local field = W.game.battle
        if field and chief and e.fired and (o.kills < o.maximum or (o.path == 9 and o.kills >= 30)) and G.roll(0, 2) == 0 then
            Growth.burst(field, e.impact.source.stack.side)
        end
        r.resume = answer
    elseif e.step == answer then
        if shot then
            if chief and not e.battle.quick and o.path == 22 and old[cell.shots] > 0 then
                write(edits[cell.shots], old[cell.shots] - 1)
                followShot(e, r)
            end
        else
            drain(e, r)
            if e.impact.role == "counter" and not e.battle.quick and chief and o.path == 13
                and o.master and e.fresh and A.chance(50) then r.follow = "counter" end
        end
        r.resume = if chief and Hits.gift(a.unit, o, 7) then shaman else weapon
    elseif e.step == shaman then
        if d.count > 0 and chief and Hits.gift(a.unit, o, 7) and (d.attack > 1 or d.defense > 1 or d.speed > 3)
            and A.chance(A.percent(o.level // 2 + 40, o.traits[6])) then
            local cut = 2 + Magic.thresholds(o.level, {30, 45, 55})
            weaken(r.target, e.impact.target, G.roll(0, 6), cut, if o.level >= 25 then 2 else 1, 1)
        end
        r.resume = weapon
    elseif e.step == weapon then
        if d.count > 0 and a.controller >= 0 then
            local h = Magic.spellLeader(e.teams[a.controller])
            if h.hero >= 0 and h.worn[if shot then 152 else 146] and A.chance(10) then
                weaken(r.target, e.impact.target, 6, 4, 1, 3)
            end
        end
        if e.slayer then r.resume = slayer
        elseif chief and o.path == 28 then r.resume = summonUndead end
    elseif e.step == slayer then
        Slayer.crush(e, r)
        if chief and o.path == 28 then r.resume = summonUndead end
    elseif e.step == summonUndead then
        if e.battle.quick or not chief or o.path ~= 28 or old[cell.summons] == 0 or e.formation.standing >= 19 then return end
        local tier = 2 + Magic.thresholds(o.kills, {21, 31, 41, 51})
        local unit = if o.master then G.roll(56, 69) else 56 + 2 * G.roll(0, tier)
        local level = team.leader.level
        local power = 20 * e.impact.target.tier + (if level >= 50 then 2 * level else level)
            + 2 * o.kills + e.impact.source.high // 10 + 10 * o.magic + o.traits[5]
        if reinforce(e.formation, r.arrival, unit, power) then
            write(edits[cell.summons], old[cell.summons] - 1)
            write(edits[cell.strength], power)
        end
    end
end

return table.freeze({action = action, strike = strike})
