--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local T = require("../api/text")
local A = require("./class_traits")
local M = require("./class_machines")
local Magic = require("./class_magic")
local Power = require("./class_spell_power")
local Ballista = require("./class_ballista")
local Effects = require("./class_effects")
local words = T.advanced_classes.magic
local battle = T.advanced_classes.battle
local percent = A.percent

local function protectedDamage(damage: number, h: E.Adventurer): number
    if h.worn[37] then damage -= 50 end
    if h.worn[39] then damage -= 50 end
    if h.worn[43] then damage -= 50 end
    return math.max(0, damage)
end

local forces = {20, 20, 30, 60, 100, 200}
local factors = {75, 90, 100, 140, 75, 70, 50, 70, 75, 60, 60, 100}
local surcharge = {1, 2, 3, 15, 12, 5, 5, 7, 7, 9, 9, 15}
local golemRates = {[32] = 60, [33] = 40, [116] = 20, [117] = 5}

local function commanderDamage(h: E.Adventurer, o: E.Officer, mana: number, multiplier: number,
    id: number, unit: number, guard: E.Adventurer?, live: boolean)
    local factor = factors[id - 14] or 0
    local cost = o.magic + (surcharge[id - 14] or 0)
    local damage = forces[o.magic + 1] + o.level * (1 + Magic.thresholds(o.level, {21, 31, 41, 46, 51}))
    damage = percent(damage, 100 + 10 * h.career.skills[25])
    damage = percent(damage, multiplier + o.traits[5] - 100 + o.level)
    damage = percent(damage, factor)
    if mana < cost then damage = damage // 2 end
    damage = percent(damage, golemRates[unit] or 100)
    if guard then
        local resistance = A.rankValue(26, guard.career.skills[26])
        damage = protectedDamage(percent(damage, 100 - resistance), guard)
        if live then
            if guard.worn[57] then resistance += 10 end
            if guard.worn[58] then resistance += 15 end
            if guard.worn[59] then resistance += 20 end
            if A.chance(resistance) then damage = 0 end
        end
    end
    return {damage = damage, cost = cost, factor = factor}
end

local function weekDamage(damage: number, week: number, own: E.DamageTeam, id: number,
    live: E.BattleDamageResult?): number
    if week == 36 then damage = A.amount(damage + own.mana) end
    if week == 8 and live then live.school.mana = 3 end
    local mask = Magic.school(id)
    if (mask == 4 and (week == 3 or week == 16)) or (mask == 2 and (week == 4 or week == 18))
        or (mask == 1 and (week == 2 or week == 14)) or (mask == 8 and (week == 1 or week == 12)) then
        damage = percent(damage, 125)
    end
    if week == 7 then damage = percent(damage, 75) end
    if week == 10 then damage = percent(damage, 110) end
    if week == 42 then damage = percent(damage, 120) end
    if week == 43 then
        local rate = 100
        for skill = 14, 17 do
            if own.career.skills[skill] > 0 then rate += 5 end
        end
        damage = percent(damage, rate)
    end
    if week == 45 then damage = percent(damage, 100 + own.leader.level) end
    if id == 15 then
        local multiplier = if week == 9 then 2 elseif week == 13 then 3 elseif week == 15 then 5 else 1
        damage = A.amount(damage * multiplier)
    end
    if week == 11 and id == 18 then damage = percent(damage, 130) end
    if (week == 17 and id == 17) or (week == 19 and id == 16) or (week == 21 and id == 21) then
        damage = percent(damage, if live then G.roll(120, 200) else 160)
    end
    return damage
end

local function show(cue: E.BattleCue, effect: number, sound: string?)
    cue.effect = effect
    cue.delay = 100
    if sound then cue.sound = sound end
end

local function influence(cast: E.HitCast, id: number, turns: number)
    cast.spell = id
    cast.turns = turns
    cast.rank = 3
end

local function trapDamage(e: E.DamageContext, damage: number, live: E.BattleDamageResult,
    foe: E.DamageTeam, note: (string) -> ()): number
    local a, d = e.impact.source.stack, e.impact.target.stack
    local m = e.school
    if e.spell == 11 then
        if a.speed > 3 then
            local loss = if m.tier <= 3 then G.roll(1, 2) elseif m.tier == 4 then G.roll(1, 3) else G.roll(2, 5)
            live.school.stride = -math.min(a.speed - 3, loss)
            note(words.mineSlows())
        end
        if m.mines > 0 and G.roll(0, 7) == 0 then
            local extra = percent(A.amount(a.count * a.health), foe.power // 2 + 10)
            damage = A.amount(damage + extra + 1500)
            live.school.mine = true
            show(live.cue, 9, "ExplosionMine.wav")
            note(words.secondMine())
        end
    elseif e.spell == 13 and damage > 0 and a.side == d.side and a.slot == d.slot then
        local wall = m.effects.turns[13]
        if wall > 0 and damage > 10 then
            influence(live.school.influence, 13, 15)
            damage = A.amount(damage * (if wall > 5 then 4 else 2))
            if wall > 5 then show(live.cue, 9, "FIREBALL.wav") else show(live.cue, 53, "ExplosionMine.wav") end
        elseif wall <= 0 then
            influence(live.school.influence, 13, 5)
        end
    end
    return damage
end

local function masteryEffects(e: E.DamageContext, own: E.DamageTeam, damage: number,
    r: E.SchoolEffects, note: (string) -> ())
    local skills, id = own.career.skills, e.spell
    if id == 15 and math.max(skills[14], skills[15], skills[16], skills[17]) >= 4 then r.arrow = true end
    if not own.human or e.school.automatic then return end
    local target = e.impact.target.stack
    if id == 21 or id == 22 then r.burn = damage // (if skills[14] == 5 then 2 else 3) end
    if (id == 16 or id == 20) and skills[16] >= 4 then
        r.speed = -math.clamp(target.speed - 3, 0, if skills[16] == 5 then 2 else 1)
        note(words.iceSlows())
    elseif (id == 18 or id == 23) and skills[17] >= 4 then
        r.defense = -math.clamp(target.defense, 0, if skills[17] == 5 then 4 else 2)
        note(words.earthBreaksArmor())
    elseif (id == 21 or id == 22) and skills[14] >= 4 then
        influence(r.influence, 21, if target.side == 0 and target.slot == 0 then 2 else 1)
        note(words.targetBurns())
    elseif A.oneOf(id, {17, 19, 57}) and skills[15] >= 4 then
        influence(r.influence, 19, 2)
        note(words.targetShocked())
    end
end

-- The preview passes no draft. Only a live hit rolls for critical damage,
-- charges mana, makes a new influence or awards the commander credit.
local function spellHit(e: E.DamageContext, damage: number, live: E.BattleDamageResult?): number
    local a, d = e.impact.source.stack, e.impact.target.stack
    local side, id = e.battle.controller, e.spell
    if side < 0 or d.side < 0 or id < 0 or id >= 70 then return damage end
    local own, foe = e.teams[side], e.teams[1 - side]
    local home, m, o = e.teams[d.side], e.school, own.officer
    local h, rival = Magic.spellLeader(own), Magic.spellLeader(foe)
    local present, opposed = h.hero >= 0, rival.hero >= 0
    local cast = m.order == "hero" and id >= 10
    local guard = if home.leader.hero < 0 then nil elseif d.side == side then h else rival
    local reduced = false
    local notes = 0
    local function note(line: string)
        if live and notes < #live.school.notes then
            live.school.notes[notes] = line
            notes += 1
        end
    end
    local function critical()
        return Magic.critical(h, if opposed then rival else nil, o, m.week, m.effects.turns[19] > 0)
    end

    if cast then
        if live and present and id <= 26 then live.school.lesson = true end
        if present and m.boosted then damage = percent(damage, 125) end
        if opposed and not Magic.officer(d.unit) then damage -= percent(damage, A.rankValue(26, rival.career.skills[26])) end
        if opposed and rival.career.path == A.Mage and damage > 1 then damage = percent(damage, 80) end
    end
    if m.opening and present and h.career.path == A.Battlemage then damage = A.amount(damage * 3) end
    if m.order == "cast" and Magic.officer(a.unit) and present then
        local trainer = A.enabled(A.SpellTrainer)
        local aim = m.aim
        -- A Brute values the army it aimed at even if the spell hits another stack.
        if live and (a.unit - 174) % 9 == 5 and m.gold < 1000000 and aim.count > 0 then
            local owner = if aim.side == side then h elseif opposed then rival else nil
            local arrow = Magic.share(h, 15, m.power, if trainer then m.upgrades[15] else 0)
            local shot = commanderDamage(h, o, own.mana, arrow, 15, aim.unit, owner, true)
            local life = A.amount(aim.count * aim.health - aim.wound)
            local gain = math.min(1000000 - m.gold, percent(math.min(life, shot.damage), o.traits[6]))
            if gain > 0 then
                live.school.gold = gain
                note(battle.bruteGold({gold = gain}))
            end
        end
        local share = Magic.share(h, id, m.power, if trainer then m.upgrade else 0)
        local attack = commanderDamage(h, o, own.mana, share, id, d.unit, guard, live ~= nil)
        damage = attack.damage
        reduced = true
        if live and not m.paid then live.school.cost = attack.cost end
        if live and side ~= d.side then
            local odds = critical()
            local chance = odds.chance
            if o.master and o.path == 4 then chance += 15 end
            if o.inherited == 4 then chance += 15 end
            if o.master and o.path == 14 then chance += 10 end
            if A.chance(chance) then
                damage = percent(damage, odds.power)
                show(live.cue, 82)
            end
        end
    end
    if live and cast and present and damage > 0 then
        live.school.dealt = math.min(damage, e.impact.target.hp)
        if own.human and side ~= d.side then
            local odds = critical()
            if A.chance(odds.chance) then
                local power = if id >= 24 and id <= 26 then odds.power - 25 else odds.power
                damage = percent(damage, power)
                show(live.cue, 82)
            end
        end
    end
    if Magic.officer(d.unit) and guard then
        local defense = A.officerProtection(home.officer, guard.career.skills[26])
        damage = percent(e.base, 100 - defense)
        reduced = false
    end
    if not reduced and guard and (id == 11 or id == 13 or Magic.bolt(id)) then damage = protectedDamage(damage, guard) end
    if live and opposed and rival.career.skills[14] >= 4 and not e.battle.quick
        and (m.order == "move" or m.order == "attack") and a.unit >= 0 then
        damage = trapDamage(e, damage, live, foe, note)
    end
    if cast and present then
        if live and damage > 0 and not e.battle.quick then masteryEffects(e, own, damage, live.school, note) end
        damage = weekDamage(damage, m.week, own, id, live)
        if damage > 0 and M.machine(d.unit) and Magic.bolt(id) then
            if live and own.ward == 3 and own.resisted < h.level and damage > d.health then
                live.school.gains = 1
                note(battle.machineEfficiency({hero = own.name}))
            end
            if guard and home.ward > 0 then damage = damage // 2 end
        end
    end
    return damage
end

-- Adjacent hexes for the Ammo Cart, Ballista and First Aid Tent. A stack
-- beside two machines receives the resistance bonus from both.
local adjacent = {
    [0] = {{1, 19, 35}, {35, 53, 69}, {137, 155, 171}},
    [1] = {{14, 15, 31, 48, 49}, {49, 48, 65, 82, 83}, {151, 150, 167, 184, 185}},
}

local function resistance(e: E.BattleEstimate, r: E.BattleEstimateResult)
    r.roundChance = true
    local hit, check = e.hit, e.resistance
    local d = hit.impact.target.stack
    if d.side < 0 then return end
    local home, foe = hit.teams[d.side], hit.teams[1 - d.side]
    local present = home.leader.hero >= 0
    local chance = r.chance
    if not check.friendly and hit.caster.hero >= 0 and hit.caster.hero == foe.leader.hero
        and not A.siegeUnit(d.unit) and (hit.spell ~= 61 or check.shooter) then
        chance = math.max(0, chance - Magic.piercing(Magic.spellLeader(foe)))
    end
    if present and hit.caster.hero ~= home.leader.hero then
        if hit.battle.round == 0 and home.career.path == A.Hunter then chance += 50 end
        if Magic.officer(d.unit) then chance += home.officer.dwarf end
        local w = Magic.spellLeader(home).worn
        for id = 57, 59 do
            if w[id] then chance += 5 end
        end
        if w[64] then chance += 10 end
        if home.career.skills[16] >= 4 and check.antiMagic then chance += 15 end
        if home.aura > 0 and d.hex >= 0 then
            for i, posts in ipairs(adjacent[d.side]) do
                if check.posts[i - 1] and A.oneOf(d.hex, posts) then chance += 5 + 5 * home.aura end
            end
        end
    end
    if present and M.machine(d.unit) and Magic.bolt(hit.spell) and home.ward >= 2 then chance = 100 end
    r.chance = math.clamp(chance, 0, 100)
end

local function estimate(e: E.BattleEstimate, r: E.BattleEstimateResult)
    local hit = e.hit
    if hit.step == "radius" or hit.step == "activeSpell" then
        Effects.query(e, r)
    elseif hit.step == "quantity" then
        Power.summon(e.cast, e.leader, e.order, r, true)
    elseif hit.step == "correction" then
        r.damage = spellHit(hit, r.damage, nil)
    elseif hit.step == "study" then
        local side = hit.battle.controller
        if side < 0 then return end
        local own = hit.teams[side]
        if own.officer.path == 24 then
            r.help = words.commanderEffect({effect = A.spellEffect(hit.spell, own.officer.traits[5])})
        elseif own.officer.path == 14 then
            local h, rival = Magic.spellLeader(own), Magic.spellLeader(hit.teams[1 - side])
            local rate = Magic.share(h, hit.spell, hit.school.power, if A.enabled(A.SpellTrainer) then hit.school.upgrade else 0)
            local shot = commanderDamage(h, own.officer, own.mana, rate, hit.spell, hit.impact.target.stack.unit,
                if rival.hero >= 0 then rival else nil, false)
            r.help = words.commanderDamage({damage = shot.damage, factor = shot.factor, mana = shot.cost})
        end
    elseif hit.step == "chance" then
        resistance(e, r)
    elseif hit.step == "fortune" then
        -- Both draws depend on who started the attack, including the
        -- answering stack's draw when only it has luck.
        local attacker = if e.answer then hit.impact.target.stack else hit.impact.source.stack
        local unit = C.creature
        if attacker.unit == unit.catapult or attacker.unit == unit.ammoCart
            or attacker.unit == unit.firstAidTent or attacker.unit == unit.arrowTowers then return end
        local side = hit.impact.source.stack.side
        if side < 0 or e.luck == 0 then return end
        local h = Magic.spellLeader(hit.teams[side])
        local luck = if h.hero < 0 then Magic.fortune(e.luck, 0, false, 0, false)
            else Magic.fortune(e.luck, h.career.skills[9], h.specialty == 9, h.level, A.count(A.sets.Fortune, h.worn) == 4)
        r.chance = luck.chance
        r.damage = math.min(1000, luck.power)
        if e.luck > 0 then
            r.fortune = "good"
            r.help = battle.goodLuck({unit = hit.impact.source.name})
        else
            r.fortune = "bad"
            r.help = battle.badLuck({unit = hit.impact.source.name})
        end
    elseif hit.step == "siege" then
        local scaled = percent(r.damage, hit.teams[e.artillery.side].efficiency)
        if scaled > 0 then r.damage = scaled end
    elseif hit.step == "artillery" then
        local ray = e.artillery
        if ray.blocked then
            r.damage = 0
            r.help = battle.blockArtillery({hero = hit.teams[1 - ray.side].name})
        else
            local h = hit.teams[ray.side]
            local limit = math.max(0, hit.impact.target.hp - 1)
            r.damage = A.amount((hit.base + ray.bonus) * ray.multiplier * h.efficiency // 100, limit)
            r.help = battle.magicArtillery({hero = h.name, damage = r.damage})
        end
    end
end

return table.freeze({
    estimate = estimate, spellHit = spellHit, protectedDamage = protectedDamage,
    commanderDamage = commanderDamage, machineDamage = Ballista.machineDamage,
})
