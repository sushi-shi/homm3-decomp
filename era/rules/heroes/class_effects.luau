--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local A = require("./career_basics")
local F = require("./class_influences")
local Round = require("./class_round_effects")
local cell = require("./class_cells")
local spell, skill = F.spell, C.skill

local function query(e: E.BattleEstimate, r: E.BattleEstimateResult)
    local hit = e.hit
    if hit.step == "radius" then
        if hit.spell == spell.berserk then r.radius = if e.cast.mastery == 3 then 1 else 0 end
        return
    end
    local side, spells = hit.impact.target.stack.side, hit.physical.target.turns
    local facts = hit.physical.reaction
    if side < 0 then return end
    if hit.spell == spell.slayer then
        r.applies = facts.casts[side].battle[spell.slayer] and spells[spell.slayer] ~= 0
    elseif hit.spell == spell.fireShield then
        r.applies = not facts.vulnerable
    end
end

local function school(mask: number): number
    if bit32.btest(mask, 2) then return skill.fireMagic end
    if bit32.btest(mask, 1) then return skill.airMagic end
    if bit32.btest(mask, 4) then return skill.waterMagic end
    return skill.earthMagic
end

local reflected = {spell.curse, spell.weakness, spell.sorrow, spell.misfortune, spell.slow, spell.berserk, spell.forgetfulness}
local function reflect(e: E.BattleEffects, r: E.BattleEffectsResult)
    local own, foe = e.side, 1 - e.side
    local team = e.teams[foe]
    if not A.oneOf(e.cast.spell, reflected) or not r.history[foe].battle[spell.mirror]
        or F.rank(team, skill.airMagic) < 4 then return end
    local choices: {number} = {}
    for i = own * 21, own * 21 + 20 do
        local t = e.members[i].actor.stack
        if t.count > 0 and not A.siegeUnit(t.unit) then table.insert(choices, i) end
    end
    if #choices == 0 then return end
    for i = foe * 21, foe * 21 + 20 do
        local m = e.members[i]
        if m.actor.stack.count > 0 and m.spells.turns[spell.mirror] > 0 then
            local chosen = choices[G.roll(0, #choices - 1) + 1]
            F.give(r, chosen, e.cast.spell, team.power)
        end
    end
end

local remembered = {
    spell.mirth, spell.protectAir, spell.protectFire, spell.protectWater, spell.protectEarth,
    spell.prayer, spell.sorrow, spell.weakness, spell.curse, spell.shield, spell.misfortune, spell.fortune,
}
local function prepare(e: E.BattleEffects, r: E.BattleEffectsResult)
    local own, id = e.side, e.cast.spell
    local team = e.teams[own]
    if id < 10 or id == spell.magicArrow or not team.human or F.rank(team, school(e.schools)) < 4 then return end
    if not A.oneOf(id, {spell.dispel, spell.frenzy, spell.antiMagic})
        and (id ~= spell.sacrifice or F.read(e, own, cell.sacrificed) == 0) then
        r.track = true
    end
    if A.oneOf(id, remembered) then
        r.history[own].battle[id] = true
        if id == spell.fortune then r.probe = id end
    elseif id >= spell.summonFire and id <= spell.summonAir then
        F.write(r, own, cell.summoned, 1)
    elseif id == spell.landMine or (id == spell.teleport and F.rank(team, skill.fireMagic) >= 4) then
        r.mines = 1
    elseif id == spell.armageddon then
        for i = own * 21, own * 21 + 20 do
            if e.members[i].actor.stack.generation > 0 then F.give(r, i, spell.protectFire, 1) end
        end
    elseif id == spell.berserk then
        F.write(r, 0, cell.berserk, 1)
        r.watch = id
    end
end

local function order(e: E.BattleEffects, r: E.BattleEffectsResult)
    local own = e.side
    local cast = e.order == "spell"
    if cast and e.cast.spell == spell.fireShield and e.aim >= 0 then
        r.marks[e.aim].value[spell.fireShield] = 1
    end
    if e.battle.quick then return end
    if cast then
        prepare(e, r)
        if e.cast.spell == spell.cure or e.cast.spell == spell.dispel then r.removal = spell.blind end
    end
    if F.read(e, 0, cell.berserk) ~= 0 then r.watch = spell.berserk end
    local m = if e.actor >= 0 then e.members[e.actor] else nil
    local team = e.teams[own]
    local rage = 0
    if m and m.actor.stack.side == own then
        if e.order == "melee" and r.history[own].round[spell.bloodlust] and m.spells.turns[spell.bloodlust] ~= 0
            and F.rank(team, skill.fireMagic) >= 4 and e.aim >= 0 then
            rage = m.actor.stack.generation
        end
        if m.spells.turns[spell.mirth] ~= 0 and F.rank(team, skill.waterMagic) >= 4 and m.actor.morale then
            for i = 0, #e.members - 1 do r.marks[i].value[spell.mirth] = 0 end
            r.marks[e.actor].value[spell.mirth] = e.battle.round + 2
        end
    end
    F.write(r, own, cell.rageActor, rage)
    if cast then reflect(e, r) end
end

local function pulse(e: E.BattleEffects, r: E.BattleEffectsResult)
    local id = e.cast.spell
    local own, foe = r.history[e.side], r.history[1 - e.side]
    if id == spell.stoneSkin then own.battle[id] = true end
    if not own.round[id] then
        if id == spell.deathRipple or id == spell.destroyUndead then
            r.morale = if id == spell.deathRipple then "foe" else "own"
            own.round[id] = true
        elseif id ~= spell.bloodlust or e.expert ~= 0 then
            for i = 0, #e.members - 1 do
                local m = e.members[i]
                if not m.affected or m.actor.stack.count <= 0 or m.spells.turns[id] == 0 then continue end
                own.round[id] = true
                if (id == spell.haste or id == spell.slow) and m.actor.siege then continue end
                if id == spell.slow and m.actor.stack.speed <= 1 then continue end
                local c = F.command(r, i)
                c.op = "boost"
                c.spell = id
            end
        end
    end
    if id == spell.haste then foe.round[spell.slow] = false end
    if id == spell.slow then foe.round[spell.haste] = false end
end

local function traps(e: E.BattleEffects, r: E.BattleEffectsResult)
    local used: {[number]: boolean} = {}
    local function lay(by: number, id: number, hex: number)
        if hex < 0 or hex >= #e.hexes or used[hex] or not e.hexes[hex].open then return end
        used[hex] = true
        local c = F.command(r, by)
        c.op = "trap"
        c.spell = id
        c.hex = hex
        c.rank = 3
        c.value = 3
    end
    local own = e.side
    if e.cast.spell == spell.quicksand then
        for i = own * 21, own * 21 + 20 do
            local m = e.members[i]
            if m.actor.shooting and m.actor.stack.count > 0 and m.second >= 0 and m.second < #e.hexes then
                lay(i, spell.quicksand, e.hexes[m.second].adjacent[if own == 1 then 4 else 1])
            end
        end
        return
    end
    local function surround(by: number, hex: number)
        if hex < 0 or hex >= #e.hexes then return end
        for dir = 0, 5 do lay(by, spell.landMine, e.hexes[hex].adjacent[dir]) end
    end
    local active = -1
    for i = 0, #e.members - 1 do
        if e.members[i].actor.active then active = i end
    end
    if active < 0 or e.members[active].actor.stack.count <= 0 then return end
    -- Teleport scans a shorter list on the attacking side.
    local last = if own == 1 then 40 else 10
    for i = own * 21, last do
        local m = e.members[i]
        local t = m.actor.stack
        if t.generation == 0 or t.hex == m.previousHex then continue end
        surround(active, t.hex)
        if m.wide then surround(active, t.hex + (if own == 1 then -1 else 1)) end
    end
end

local function martyr(e: E.BattleEffects, r: E.BattleEffectsResult)
    if e.donor < 0 or not e.returnable then return end
    local initial = math.max(1, e.members[e.donor].actor.stack.initial)
    local a = r.arrival
    a.count = 1
    -- Scale the arriving stack after the hero's own bonuses have landed.
    a.health.times = initial
    a.health.divisor = 3
    a.damage.times = initial
    a.damage.divisor = 1
    a.spells[0].spell = spell.sacrifice
    a.spells[0].turns = 10
    a.spells[0].rank = 3
    a.spells[1].spell = spell.haste
    a.spells[1].turns = 3
    a.spells[1].rank = 3
end

local gifts = {
    spell.shield, spell.airShield, spell.fireShield, spell.protectAir, spell.protectFire,
    spell.protectWater, spell.protectEarth, spell.mirror, spell.bless, spell.bloodlust,
    spell.precision, spell.stoneSkin, spell.prayer, spell.mirth, spell.fortune, spell.haste,
    spell.slayer, spell.counterstrike,
}
local function improve(e: E.BattleEffects, r: E.BattleEffectsResult)
    local own, foe, id = e.side, 1 - e.side, e.cast.spell
    local team = e.teams[own]
    local water = F.rank(team, skill.waterMagic)
    if A.oneOf(id, {spell.stoneSkin, spell.bloodlust, spell.haste, spell.slow, spell.deathRipple, spell.destroyUndead}) then
        pulse(e, r)
    elseif id == spell.forceField then
        r.wall = e.wall
    elseif id == spell.weakness then
        for i = 0, #e.members - 1 do
            if e.members[i].affected then
                r.marks[i].value[id] = 1
                r.marks[i].expire = id
            end
        end
    elseif id == spell.cure then
        r.history[foe].round[spell.slow] = false
    elseif id == spell.curse then
        r.history[foe].round[spell.bless] = false
    elseif id == spell.bless or id == spell.precision then
        if id == spell.bless then r.history[own].round[id] = true end
        for i = own * 21, own * 21 + 20 do
            if e.members[i].actor.stack.generation > 0 then r.marks[i].value[id] = 1 end
        end
    elseif A.oneOf(id, {spell.airShield, spell.mirror, spell.counterstrike, spell.slayer}) then
        r.history[own].battle[id] = true
    elseif id >= spell.summonFire and id <= spell.summonAir then
        F.write(r, own, cell.lastSummon + id - spell.summonFire, e.battle.round + 1)
    elseif id == spell.clone then
        for i = 0, #e.members - 1 do
            local a = e.members[i].actor
            if a.clone and a.stack.count > 0 then
                local c = F.command(r, i)
                c.op = "count"
                c.value = A.amount((a.stack.count * (if water == 5 then 135 else 125) + 99) // 100)
            end
        end
    elseif id == spell.resurrection then
        local gift = gifts[G.roll(0, #gifts - 1) + 1]
        if e.aim >= 0 then F.give(r, e.aim, gift, 2) end
    elseif id == spell.ray and e.aim >= 0 then
        local marks = r.marks[e.aim].value
        marks[id] = math.min(1000, marks[id] + 1)
        if e.members[e.aim].spells.turns[spell.stoneSkin] ~= 0 then
            local c = F.command(r, e.aim)
            c.op = "cancel"
            c.spell = spell.stoneSkin
        end
    elseif id == spell.forgetfulness and water >= 4 then
        for i = 0, #e.members - 1 do
            if e.members[i].spells.turns[id] ~= 0 and G.roll(0, 99) < team.power // 5 + (if water == 5 then 10 else 5) then
                F.give(r, i, spell.berserk, 1)
            end
        end
    elseif id == spell.sacrifice then
        martyr(e, r)
    elseif id == spell.quicksand or id == spell.teleport then
        traps(e, r)
    elseif id == spell.earthquake then
        for i = foe * 21, foe * 21 + 20 do
            local t = e.members[i].actor.stack
            if t.count == 0 then continue end
            if G.roll(0, 99) < math.min(30, team.power * 3 // 10 + 15) then F.give(r, i, spell.paralyze, 1, 0) end
            if t.shots > 0 and G.roll(0, 1) == 1 then
                local c = F.command(r, i)
                c.op = "shots"
                c.value = math.max(0, t.shots - 3)
                c.visual = 48
            end
        end
    elseif id == spell.animate and e.aim >= 0 and F.read(e, own, cell.animated) == 0 then
        local a = e.members[e.aim].actor
        if a.stack.side == own and a.undead and a.hp > e.life then
            r.marks[e.aim].value[id] = 1
            F.write(r, own, cell.animated, 1)
        end
    end
end

local function cure(e: E.BattleEffects, r: E.BattleEffectsResult)
    local own, cast = e.side, e.cast
    local team = e.teams[own]
    local heal = team.power * cast.factor + cast.effect[3]
    if F.rank(team, skill.waterMagic) == 5 then heal += 100 end
    if team.leader.spellSpecialty == spell.cure then heal *= if team.leader.level >= 50 then 4 else 2 end
    for i = own * 21, own * 21 + 20 do
        local a = e.members[i].actor
        local t = a.stack
        if t.count < 1 or t.initial < 1 or t.health < 1 or a.clone or a.summoned
            or (t.count == t.initial and t.wound == 0) then continue end
        local c = F.command(r, i)
        c.op = "heal"
        c.value = A.amount(heal)
    end
end

local function aftermath(e: E.BattleEffects, r: E.BattleEffectsResult)
    if e.returned then F.write(r, e.side, cell.sacrificed, 1) end
    if e.pending and e.cast.spell == spell.cure then cure(e, r) end
    if F.rank(e.teams[1 - e.side], skill.fireMagic) >= 4 then
        for i = 0, #e.members - 1 do
            local m = e.members[i]
            -- Removal stores the old mastery plus one. Zero means no cancellation.
            if m.removed == 4 and m.actor.stack.count > 0 and m.spells.turns[spell.blind] == 0 then
                F.give(r, i, spell.blind, 1, 2)
            end
        end
    end
    if e.order == "melee" and e.actor >= 0 and e.bodies then
        local generation = F.read(e, e.side, cell.rageActor)
        if generation > 0 and generation == e.members[e.actor].actor.stack.generation then
            local c = F.command(r, e.actor)
            c.op = "attack"
            c.value = 3
            c.sound = "BLOODLUS.wav"
        end
    end
end

local function entrench(e: E.BattleEffects, r: E.BattleEffectsResult)
    for i = 0, #e.members - 1 do
        local m = e.members[i]
        if m.nearWall and not m.fortified and m.originalHealth > 0 then
            local c = F.command(r, i)
            c.op = "fortify"
            c.spell = spell.forceField
            c.sound = "MAGCHDRN.wav"
            c.visual = 77
        elseif m.fortified and not m.nearWall then
            F.command(r, i).op = "release"
        end
    end
end

local function exhaust(e: E.BattleEffects, r: E.BattleEffectsResult)
    local spread = F.read(e, 0, cell.spread) ~= 0
    local aim = if e.aim >= 0 then e.members[e.aim] else nil
    for i = 0, #e.members - 1 do
        local m = e.members[i]
        if i % 21 >= (if i < 21 then 10 else 9) or m.actor.stack.count == 0
            or m.before <= 0 or m.spells.turns[spell.berserk] ~= 0 then continue end
        F.give(r, i, spell.slow, 2).visual = 19
        if aim and not spread and not A.siegeUnit(aim.actor.stack.unit) and aim.spells.turns[spell.berserk] == 0
            and G.roll(0, 5) == 1 then
            F.give(r, e.aim, spell.berserk, 2).visual = 35
            spread = true
            F.write(r, 0, cell.spread, 1)
        end
    end
end

local function resolve(e: E.BattleEffects, r: E.BattleEffectsResult)
    -- Take another snapshot only when an earlier effect could have changed
    -- the board that the next group reads.
    if e.step == 0 and e.pending and not e.battle.quick then
        improve(e, r)
        if r.wall or r.count > 0 or r.arrival.count > 0 or r.morale ~= "none" then
            r.resume = 1
            return
        end
    end
    if e.step <= 1 and not e.battle.quick then
        aftermath(e, r)
        if r.count > 0 then
            r.resume = 2
            return
        end
    end
    local berserk = not e.battle.quick and F.read(e, 0, cell.berserk) ~= 0
    if e.step <= 2 then
        entrench(e, r)
        if berserk and r.count > 0 then
            r.resume = 3
            return
        end
    end
    if berserk then exhaust(e, r) end
end

local function effects(e: E.BattleEffects, r: E.BattleEffectsResult)
    if e.phase == "order" then order(e, r)
    elseif e.phase == "resolve" then resolve(e, r)
    elseif e.phase == "round" then Round.round(e, r)
    elseif e.phase == "turn" then Round.turn(e, r)
    elseif e.phase == "summoned" then Round.summoned(e, r)
    elseif e.phase == "terrain" then entrench(e, r) end
end

return table.freeze({effects = effects, query = query})
