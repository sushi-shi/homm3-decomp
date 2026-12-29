--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local A = require("./career_basics")
local F = require("./class_influences")
local cell = require("./class_cells")
local spell, skill, unit = F.spell, C.skill, C.creature

local elements = {
    {school = skill.fireMagic, normal = unit.fireElemental, greater = unit.energyElemental},
    {school = skill.earthMagic, normal = unit.earthElemental, greater = unit.magmaElemental},
    {school = skill.waterMagic, normal = unit.waterElemental, greater = unit.iceElemental},
    {school = skill.airMagic, normal = unit.airElemental, greater = unit.stormElemental},
}

local function summoned(e: E.BattleEffects, r: E.BattleEffectsResult)
    if e.actor < 0 then return end
    local id = e.cast.spell
    if id == spell.summonWater then
        r.history[e.side].water = true
    elseif id == spell.summonEarth then
        r.history[e.side].earth = true
    elseif id == spell.summonFire then
        F.give(r, e.actor, spell.fireShield, 99)
    elseif id == spell.summonAir then
        local c = F.command(r, e.actor)
        c.op = "speed"
        c.value = 1
    end
end

local function turn(e: E.BattleEffects, r: E.BattleEffectsResult)
    if e.battle.quick or e.teams[e.side].leader.hero < 0 then return end
    local left, right = r.history[0], r.history[1]
    if not (left.water or left.earth or right.water or right.earth) then return end
    left.water, left.earth = false, false
    right.water, right.earth = false, false
    for i = 0, #e.members - 1 do
        local a = e.members[i].actor
        local t = a.stack
        if t.count <= 0 or not a.summoned then continue end
        local team = r.history[t.side]
        if t.unit == unit.earthElemental or t.unit == unit.magmaElemental then team.earth = true end
        if t.unit == unit.waterElemental or t.unit == unit.iceElemental then team.water = true end
    end
end

local function settle(e: E.BattleEffects, r: E.BattleEffectsResult)
    for i = 0, #e.members - 1 do
        local m = e.members[i]
        local t = m.actor.stack
        if t.generation == 0 then continue end
        if m.boosted then
            local c = F.command(r, i)
            c.op = "withdraw"
        end
        local marks = r.marks[i].value
        if marks[spell.weakness] > 0 then
            marks[spell.weakness] = math.min(26, marks[spell.weakness] + 1)
        end
        if t.count <= 0 or not m.actor.summoned or F.read(e, t.side, cell.summoned) == 0 then continue end
        local team = e.teams[t.side]
        for j, kind in ipairs(elements) do
            local key = cell.lastSummon + j - 1
            local last = F.read(e, t.side, key)
            -- Store round plus one so round zero remains distinct from no call.
            if last == 0 and F.read(e, 1 - t.side, key) == 0 then continue end
            if e.battle.round > math.max(1, last) then continue end
            local grand = F.rank(team, kind.school) == 5
            if t.unit == (if grand then kind.greater else kind.normal) then
                local c = F.command(r, i)
                c.op = "grow"
                c.value = A.percent(t.count, team.power // 2 + (if grand then 120 else 110))
            end
        end
    end
end

-- Rolls include the gaps between harmful spells. Skipping those entries
-- changes the next roll for the rest of the battle.
local guards = {
    {id = spell.protectAir, school = skill.airMagic, first = spell.hypnotize, last = spell.hypnotize,
        harmful = {spell.hypnotize}},
    {id = spell.protectFire, school = skill.fireMagic, first = spell.curse, last = spell.blind,
        harmful = {spell.curse, spell.misfortune, spell.berserk, spell.blind}},
    {id = spell.protectWater, school = skill.waterMagic, first = spell.weakness, last = spell.blind,
        harmful = {spell.weakness, spell.forgetfulness}},
    {id = spell.protectEarth, school = skill.earthMagic, first = spell.sorrow, last = spell.blind,
        harmful = {spell.sorrow, spell.slow}},
}

local function cleanse(e: E.BattleEffects, r: E.BattleEffectsResult)
    for side = 0, 1 do
        local team, history = e.teams[side], r.history[side].battle
        if team.leader.hero < 0 or not (history[spell.protectAir] or history[spell.protectFire]
            or history[spell.protectWater] or history[spell.protectEarth]) then continue end
        for i = side * 21, side * 21 + 20 do
            local m = e.members[i]
            if m.actor.stack.generation == 0 then continue end
            for _, guard in ipairs(guards) do
                local spells, rank = m.spells, F.rank(team, guard.school)
                if spells.turns[guard.id] <= 0 or spells.rank[guard.id] ~= 3 or rank < 4 then continue end
                local chance = math.min(75, team.power // 2 + (if rank == 5 then 30 else 10))
                for id = guard.first, guard.last do
                    local roll = G.roll(0, 99)
                    if roll < chance and spells.turns[id] > 0 and A.oneOf(id, guard.harmful) then
                        local c = F.command(r, i)
                        c.op = "duration"
                        c.spell = id
                        c.value = 1
                        c.sound = "CURE.wav"
                    end
                end
            end
        end
    end
end

local function burning(e: E.BattleEffects, r: E.BattleEffectsResult)
    r.clearFire = true
    if e.battle.quick then return end
    for i = 0, #e.members - 1 do
        local m = e.members[i]
        local t = m.actor.stack
        if t.count <= 0 or t.unit == unit.arrowTowers or m.spells.turns[spell.fireball] <= 0 then continue end
        local c = F.command(r, i)
        c.op = "burn"
        c.spell = spell.fireball
        c.value = e.fire
        r.massEffect = 8
        r.massSound = "Fireblst.wav"
    end
end

local once = {spell.slow, spell.haste, spell.bless, spell.stoneSkin, spell.bloodlust, spell.deathRipple, spell.destroyUndead}
local function round(e: E.BattleEffects, r: E.BattleEffectsResult)
    if e.step == 0 then
        r.resetMorale = true
        if not e.battle.quick then
            if e.battle.round ~= 0 then settle(e, r) end
            F.write(r, 0, cell.spread, 0)
            for side = 0, 1 do
                for _, id in ipairs(once) do r.history[side].round[id] = false end
            end
        end
        if e.battle.round == 0 then return end
        if r.count > 0 then
            r.resume = 1
            return
        end
    end
    if e.step <= 1 then
        cleanse(e, r)
        if r.count > 0 then
            r.resume = 2
            return
        end
    end
    burning(e, r)
end

return table.freeze({round = round, turn = turn, summoned = summoned})
