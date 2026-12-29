--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local A = require("./class_traits")
local M = require("./class_machines")
local Magic = require("./class_magic")
local cell = M.cell

local boltPower = {20, 30, 50, 80}
local function volley(e: E.BattleDamage, r: E.BattleDamageResult, side: number)
    local hit, extra = e.hit, r.secondary
    local team = hit.teams[side]
    local levels = hit.physical.plans[side].levels
    local rank = levels[12]
    if rank > 0 then
        local old = if side == 1 then e.right else e.left
        local edits = if side == 1 then r.right else r.left
        local inferno = rank == 3 and old[cell.firedVolley] == 0
        extra.effect = if inferno then 9 else 53
        extra.radius = if inferno then 2 else 1
        extra.nearby = r.damage // M.gradeValue(rank, 5, 3, 2)
        edits[cell.firedVolley].write = true
        edits[cell.firedVolley].value = 1
    end
    rank = levels[13]
    if rank > 0 then
        r.damage = A.amount(r.damage + M.gradeValue(rank, 20, 30, 50) + team.power * M.gradeValue(rank, 5, 10, 15))
        if rank == 3 then
            local foe = Magic.spellLeader(hit.teams[1 - side])
            local odds = Magic.critical(Magic.spellLeader(team), if foe.hero >= 0 then foe else nil,
                team.officer, hit.school.week, hit.physical.target.turns[19] > 0)
            if A.chance(odds.chance) then
                r.damage = A.percent(r.damage, odds.power)
                extra.flash = 82
            end
        end
    end
    rank = levels[14]
    if A.chance(M.gradeValue(rank, 15, 20, 50)) then
        local offset = G.roll(0, 6) // 2
        extra.spell = 15 + offset
        extra.power = A.amount(math.max(1, team.power // M.gradeValue(rank, 4, 2, 1)) * boltPower[offset + 1])
    end
end

local rates = {{50, 25, 10}, {75, 30, 15}, {100, 35, 20}}
local losses = {1, 2, 3, 4, 5, 10, 15, 25, 100, 1000}
local function cripple(e: E.BattleDamage, r: E.BattleDamageResult, owner: number)
    local rank = e.hit.physical.plans[owner].levels[2]
    if rank == 0 or e.hit.teams[owner].leader.hero < 0 then return end
    local hits = bit32.rshift(bit32.band(e.targetMark, cell.cripplingMask), cell.cripplingShift)
    if not A.chance(rates[rank][1 + math.min(hits, 2)]) then return end
    local target = e.hit.impact.target.stack
    local p = r.physical
    p.attack = -math.clamp(target.attack - 1, 0, 4)
    p.defense = -math.clamp(target.defense - 1, 0, 4)
    p.speed = -math.clamp(target.speed - 3, 0, 1)
    if rank == 3 then
        local index = Magic.thresholds(target.health, {21, 51, 76, 101, 201, 401, 601, 1001, 100001})
        r.secondary.health = -math.clamp(target.health - 3, 0, losses[index + 1])
    end
    if hits < 3 then
        r.targetMark.write = true
        r.targetMark.value = e.targetMark + bit32.lshift(1, cell.cripplingShift)
    end
    p.shown[0] = 14
    r.cue.sound = "DWRFDFND.wav"
end

local function machineDamage(e: E.BattleDamage, r: E.BattleDamageResult)
    local hit = e.hit
    local impact, physical = hit.impact, hit.physical
    local a, d = impact.source.stack, impact.target.stack
    local owner = hit.battle.controller
    if a.side < 0 or d.side < 0 or owner < 0 then return end
    local team = hit.teams[a.side]
    local shot = impact.ranged and not physical.opening and hit.battle.order == 7
    if shot and impact.kind == "shot" and a.unit == 146 then
        if team.leader.hero >= 0 then volley(e, r, a.side) end
        cripple(e, r, owner)
    end

    local fire = physical.plans[a.side].levels[17]
    if shot and (impact.kind == "shot" or impact.kind == "fireball") and team.leader.hero >= 0 and fire > 0
        and not A.fireproof(d.unit) and not (physical.target.turns[31] > 0 and physical.target.rank[31] == 3) then
        local h = Magic.spellLeader(team)
        if h.worn[5] then
            local rate = M.gradeValue(fire, 10, 15, 30) + (if h.worn[81] then 5 else 0)
            r.physical.burn = A.percent(r.damage, rate)
            if r.physical.burn > 0 then
                local cast = r.physical.casts[0]
                cast.spell = 21
                cast.turns = if d.side == 0 and d.slot == 0 then 2 else 1
                cast.rank = 3
            end
        end
    end

    local trap = physical.plans[d.side].levels[15]
    if trap > 0 and (d.unit == 148 or (trap == 3 and M.machine(d.unit))) and hit.teams[d.side].leader.hero >= 0
        and physical.human and not impact.ranged and (impact.kind == "melee" or impact.kind == "around")
        and impact.target.hp > 0 and r.damage >= impact.target.hp then
        local rank = if team.leader.hero >= 0 then team.career.skills[26] else 0
        local base = a.count * a.health // 4 + M.gradeValue(trap, 2000, 2500, 3500)
        r.secondary.recoil = A.percent(base, 100 - 5 * rank)
        local cue = r.secondary.cue
        cue.message = T.advanced_classes.battle.boobyTrap({target = impact.target.name})
        cue.sound = "ExplosionMine.wav"
        cue.effect = C.effect.fireblast
        cue.delay = 100
    end
end

return table.freeze({machineDamage = machineDamage})
