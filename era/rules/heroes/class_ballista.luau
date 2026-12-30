--!strict
-- The improvements of the war machines that show in a blow or a shot.
local C = require("../api/catalog")
local G = require("../api/game")
local Hex = require("../api/hex")
local T = require("../api/text")
local W = require("../api/world")
local A = require("./class_traits")
local Facts = require("./class_facts")
local Field = require("./class_field")
local M = require("./class_machines")
local Magic = require("./class_magic")
local Reaction = require("./class_reaction")
local Records = require("./class_records")
local spell, mark, kept = C.spell, Field.mark, Field.kept
local ui = W.ui

local function levelsOf(own: Field.Team?): Records.Levels?
    return if own and own.hero.owner then Facts.plan(own.hero).levels else nil
end

local boltPower = {20, 30, 50, 80}
local function volley(b: Reaction.Blow, own: Field.Team, levels: Records.Levels)
    local battle, a, d = b.battle, b.source, b.target
    local rank = levels[Records.upgrade.explodingArrow]
    if rank > 0 then
        -- The first shot of a round sets a wider place on fire.
        local inferno = rank == Records.grade.ultimate and not kept.volley:on(a.side)
        local nearby, radius = b.amount // M.gradeValue(rank, 5, 3, 2), if inferno then 2 else 1
        kept.volley:set(a.side, 1)
        d:show(if inferno then C.effect.fireblast else C.effect.spontaneousCombustion)
        for _, stack in ipairs(battle:stacks(d.side)) do
            if nearby > 0 and stack ~= d and stack.alive and Hex.distance(stack.front, d.front) <= radius then
                stack:lose(math.min(nearby, stack.life), C.effect.none)
            end
        end
    end
    rank = levels[Records.upgrade.magicArrow]
    if rank > 0 then
        b.amount = A.amount(b.amount + M.gradeValue(rank, 20, 30, 50) + own.power * M.gradeValue(rank, 5, 10, 15))
        if rank == Records.grade.ultimate then
            local odds = Magic.critical(own.leader, if b.rival then b.rival.leader else nil, own.officer,
                W.game.magicWeek, d:effect(spell.chainLightning) > 0)
            if A.chance(odds.chance) then
                b.amount = A.percent(b.amount, odds.power)
                d:show(C.effect.poof)
            end
        end
    end
    rank = levels[Records.upgrade.spellTrigger]
    if A.chance(M.gradeValue(rank, 15, 20, 50)) and a.alive and d.alive then
        local offset = G.roll(0, 6) // 2
        a:blast(spell.magicBolt + offset, d.hex,
            A.amount(math.max(1, own.power // M.gradeValue(rank, 4, 2, 1)) * boltPower[offset + 1]), false)
    end
end

local rates: {[Records.Grade]: {C.Amount}} = {{50, 25, 10}, {75, 30, 15}, {100, 35, 20}}
local losses: {C.Amount} = {1, 2, 3, 4, 5, 10, 15, 25, 100, 1000}
local function cripple(b: Reaction.Blow, levels: Records.Levels?)
    local rank, d = if levels then levels[Records.upgrade.cripplingBlow] else 0, b.target
    if rank == 0 then return end
    local hits = mark.crippled:get(d)
    if not A.chance(rates[rank][1 + math.min(hits, 2)]) then return end
    d.attack -= math.clamp(d.attack - 1, 0, 4)
    d.defense -= math.clamp(d.defense - 1, 0, 4)
    d.speed -= math.clamp(d.speed - 3, 0, 1)
    if rank == Records.grade.ultimate then
        local index = Magic.thresholds(d.health, {21, 51, 76, 101, 201, 401, 601, 1001, 100001})
        d.health -= math.clamp(d.health - 3, 0, losses[index + 1])
    end
    if hits < 3 then mark.crippled:set(d, hits + 1) end
    d:show(C.effect.disruptiveRayBurst)
    ui:sound("DWRFDFND.wav")
end

local function shoot(b: Reaction.Blow)
    local battle, a, d = b.battle, b.source, b.target
    local levels, trapped = levelsOf(b.own), levelsOf(b.foe)
    local shot = b.event.ranged and b.fought and Field.current(battle) == "shoot"
    if shot and b.kind == "shot" and a.creature == C.creature.ballista then
        if b.own and levels then volley(b, b.own, levels) end
        cripple(b, levelsOf(b.acting))
    end

    local fire = if levels then levels[Records.upgrade.fireArrow] else 0
    if shot and (b.kind == "shot" or b.kind == "fireball") and b.own and fire > 0 and b.own.leader.worn[C.item.ammoCart]
        and not A.fireproof(d.creature) and not (d:effect(spell.protectionFromFire) > 0
            and d:effectRank(spell.protectionFromFire) == C.mastery.expert) then
        local rate = M.gradeValue(fire, 10, 15, 30) + (if b.own.leader.worn[C.item.orbOfTempestuousFire] then 5 else 0)
        local burn = A.percent(b.amount, rate)
        if burn > 0 then Reaction.ignite(battle, d, burn) end
    end

    local trap = if trapped then trapped[Records.upgrade.boobyTrap] else 0
    if trap > 0 and (d.creature == C.creature.ammoCart
            or (trap == Records.grade.ultimate and C.creatures.machine(d.creature))) and Field.played(battle)
        and (b.kind == "melee" or b.kind == "around") and d.alive and b.amount >= d.life then
        local base = a.count * a.health // 4 + M.gradeValue(trap, 2000, 2500, 3500)
        local recoil = A.percent(base, 100 - 5 * Field.rank(b.own, C.skill.magicResistance))
        ui:log(T.advanced_classes.battle.boobyTrap({target = d.name}))
        ui:sound("ExplosionMine.wav")
        a:show(C.effect.fireblast)
        -- Nothing is left of a stack that the mine tears apart.
        if recoil >= a.life then a:fade() end
        if recoil > 0 then a:lose(math.min(recoil, a.life), C.effect.none) end
    end
end

return table.freeze({shoot = shoot, levelsOf = levelsOf})
