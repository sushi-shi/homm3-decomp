--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local A = require("./class_traits")
local cell = require("./class_cells")
local Magic = require("./class_magic")
local Hits = require("./class_spell_hits")
local spell = require("./class_influences").spell
local skill = C.skill

local function writeMark(result: E.BattleDamageResult, mask: number)
    result.targetMark.write = true
    -- The game stores the entire 32-bit mask in a signed cell.
    result.targetMark.value = if mask >= 2147483648 then mask - 4294967296 else mask
end

local function capacity(rank: number, power: number, doubled: boolean): number
    local points = if rank == 5 then power * 15 + 150 else power * 10 + 100
    return if doubled then points * 2 else points
end

local function flames(skills: {number}, power: number, orb: boolean, upgrade: number): number
    local rank = skills[skill.fireMagic]
    local rate = if rank == 5 then 125 elseif rank == 4 then 115 else 100
    local n = A.percent(power * 15 + 50 * (1 + math.min(3, rank)), rate) + 50 * upgrade
    n = A.percent(n, 100 + 10 * skills[skill.sorcery])
    return if orb then A.percent(n, 125) else n
end

local function ward(e: E.BattleDamage, r: E.BattleDamageResult)
    local target = e.hit.impact.target
    local facts = e.hit.physical.reaction
    if not facts.casting or not facts.casts[1 - facts.controller].battle[spell.shield]
        or e.hit.physical.target.turns[spell.shield] == 0 then return end
    if e.hit.battle.quick or e.hit.spell < 10 or r.damage <= 0 or target.stack.side < 0
        or target.summoned or bit32.btest(e.targetMark, cell.magicWard) then return end
    local team = e.hit.teams[target.stack.side]
    local rank = team.career.skills[skill.earthMagic]
    if team.leader.hero < 0 or rank < 4 then return end
    local shield = Magic.spellLeader(team).worn[C.item.dragonScaleShield]
    local taken = math.min(r.damage, capacity(rank, team.power, shield))
    if taken <= 0 then return end
    writeMark(r, bit32.bor(e.targetMark, cell.magicWard))
    r.damage -= taken
    r.cue.message = T.advanced_classes.magic.spellWard({damage = taken})
    r.cue.sound = "CRUSDFND.wav"
end

local function reflection(hit: E.DamageContext, r: E.BattleDamageResult)
    local source, target = hit.impact.source.stack, hit.impact.target.stack
    if source.side < 0 or target.controller < 0 then return end
    local shield = hit.teams[source.side]
    local foe = hit.teams[target.controller]
    local damage = hit.base // 5
    if hit.school.cast and shield.leader.hero >= 0 then
        local upgrade = if A.enabled(A.SpellTrainer) then hit.school.upgrade else 0
        local orb = Magic.spellLeader(shield).worn[C.item.orbOfTempestuousFire]
        damage += flames(shield.career.skills, shield.power, orb, upgrade)
    end
    if foe.leader.hero >= 0 then
        local h = Magic.spellLeader(foe)
        local rank = h.career.skills[skill.resistance]
        local resist = A.rankValue(skill.resistance, rank)
        local officer = Magic.officer(target.unit)
        if not officer then damage = A.percent(damage, 100 - resist) end
        local chance = resist
        if h.worn[C.item.garnitureOfInterference] then chance += 10 end
        if h.worn[C.item.surcoatOfCounterpoise] then chance += 15 end
        if h.worn[C.item.bootsOfPolarity] then chance += 20 end
        if A.chance(chance) then damage = 0 end
        damage = Hits.protectedDamage(damage, h)
        if officer then damage = A.percent(damage, 100 - A.officerProtection(foe.officer, rank)) end
    end
    r.damage = math.clamp(if hit.school.guarded then damage // 2 else damage, 1, 2147483647)
end

local function steal(target: E.BattleActor, fx: E.PhysicalEffects)
    local text = T.advanced_classes.battle
    local r = fx.reaction
    local kind = G.roll(1, 4)
    if kind == 1 then
        local loss = math.clamp(target.stack.attack - 1, 0, 4)
        if loss == 0 then return end
        r.steal = "attack"
        r.stolen = loss
        A.tell(fx.notes, text.stealAttack({attack = loss}))
    elseif kind == 2 then
        local loss = math.clamp(target.stack.defense - 1, 0, 4)
        if loss == 0 then return end
        r.steal = "defense"
        r.stolen = loss
        A.tell(fx.notes, text.stealDefense({defense = loss}))
    elseif kind == 3 then
        if target.stack.speed <= 3 then return end
        r.steal = "speed"
        r.stolen = 1
        A.tell(fx.notes, text.stealSpeed({speed = 1}))
    else
        if target.low <= 1 then return end
        r.steal = "damage"
        r.stolen = 1
        A.tell(fx.notes, text.stealDamage({damage = 1}))
    end
    A.tell(fx.sounds, "MAGCHDRN.wav")
end

local function rank(team: E.DamageTeam, id: number): number
    return if team.leader.hero >= 0 then team.career.skills[id] else 0
end

-- A stack can carry an enchantment from a creature. Consult the casting
-- history to distinguish that from a hero's spell this round or battle.
local function reaction(event: E.BattleDamage, result: E.BattleDamageResult)
    local hit, impact = event.hit, event.hit.impact
    local source, target = impact.source.stack, impact.target.stack
    if source.side < 0 or target.side < 0 or hit.battle.controller < 0 or impact.kind == "behind" then return end
    local p, e = hit.physical, hit.physical.reaction
    local fx, r = result.physical, result.physical.reaction
    local actor, victim = p.source.turns, p.target.turns
    local marks, aimMarks = e.source.value, e.aimMarks.value
    local cast, other, against = e.casts[source.side], e.casts[1 - source.side], e.casts[target.side]
    local own, foe = hit.teams[source.side], hit.teams[target.side]
    local air, water, earth = rank(own, skill.airMagic), rank(own, skill.waterMagic), rank(own, skill.earthMagic)
    local fireGuard, earthGuard = rank(foe, skill.fireMagic), rank(foe, skill.earthMagic)
    local airGuard, waterGuard = rank(foe, skill.airMagic), rank(foe, skill.waterMagic)
    local direct = impact.direct and impact.source.active and p.aimed
    local reply = impact.role == "counter" or impact.role == "extraCounter"
    local melee = impact.kind == "melee" or impact.kind == "around"
    local shot = impact.kind == "shot" or impact.kind == "fireball" or impact.kind == "cloud"
    local plain = melee or impact.kind == "shot"
    local order = p.order ~= "none"
    local visible = not hit.battle.quick
    local mark = event.targetMark
    local damage = result.damage
    local text = T.advanced_classes.battle

    local function avoid()
        damage = 0
        result.stop = true
        A.tell(fx.sounds, "AIRSHELD.wav")
        A.tell(fx.notes, text.airShield())
    end

    if visible and plain then
        if order and other.battle[50] and actor[50] ~= 0 and earthGuard >= 4 and impact.target.tier > impact.source.tier then
            local after = A.percent(damage, 100 - 5 * (impact.target.tier - impact.source.tier))
            if after > 0 then damage = after end
        end
        if victim[47] ~= 0 and air >= 4 then
            damage = A.amount(damage + source.count * e.target.value[spell.ray] * (if air == 5 then 2 else 1))
        end
        if against.battle[46] and victim[46] ~= 0 and earthGuard >= 4 then
            if bit32.btest(mark, cell.stoneHit) then
                fx.defense += 1
                A.tell(fx.sounds, "SHIELD.wav")
                A.show(fx.shown, 54)
            end
            mark = bit32.bxor(mark, cell.stoneHit)
        end
        if order and cast.battle[48] and actor[48] ~= 0 and water >= 4 and impact.target.undead then
            damage = A.percent(damage, math.min(125, own.power * 2 // 5 + (if water == 5 then 105 else 100)))
        end
        local weakRounds = marks[spell.weakness] - 1
        if weakRounds > 0 and actor[45] ~= 0 and waterGuard >= 4 and damage > 0 then
            damage = math.max(1, A.percent(damage, 100 - 4 * weakRounds))
        end
        if other.battle[27] and victim[27] ~= 0 and not bit32.btest(mark, cell.physicalWard)
            and not impact.target.summoned and earthGuard >= 4 then
            local shield = Magic.spellLeader(foe).worn[C.item.dragonScaleShield]
            local blocked = math.min(damage, capacity(earthGuard, foe.power, shield))
            damage -= blocked
            if damage == 0 then result.stop = true end
            A.tell(fx.notes, text.shield({damage = blocked}))
            A.tell(fx.sounds, "CRUSDFND.wav")
            mark = bit32.bor(mark, cell.physicalWard)
        end
        if other.battle[42] and actor[42] ~= 0 and fireGuard >= 4 then
            local count = 1
            for _, spell in ipairs({45, 47, 50, 52, 54, 61, 62}) do
                if actor[spell] ~= 0 then count += 1 end
            end
            damage = A.percent(damage, 100 - 5 * count)
        end
        if other.battle[52] and actor[52] ~= 0 and fireGuard >= 4 and A.chance(25) then
            local grand = fireGuard == 5
            local rate = math.min(if grand then 60 else 50, foe.power // 2 + (if grand then 25 else 20))
            damage -= A.percent(damage, rate)
            A.tell(fx.sounds, "MISFORT.wav")
            r.sourceShown = 48
        end
        if order and cast.battle[51] and actor[51] ~= 0 and air >= 4 and not A.siegeUnit(source.unit)
            and not A.siegeUnit(target.unit) and e.probe == spell.fortune and e.vulnerable
            and A.chance(own.power // 2 + (if air == 5 then 30 else 20)) then
            steal(impact.target, fx)
        end
    end

    -- Blind from Hypnotize uses the controlling side's Air skill.
    if visible and direct and not reply and source.controller == hit.battle.controller and source.side ~= source.controller
        and actor[60] > 0 and ((p.order == "attack" and melee) or (p.order == "shoot" and shot)) then
        local controller = hit.teams[source.controller]
        local mastery = rank(controller, skill.airMagic)
        if mastery >= 4 then fx.blind = A.chance(controller.power + (if mastery == 5 then 40 else 20)) end
    end
    local pool = impact.target.hp
    if marks[spell.animate] > 0 and impact.source.active and e.controller == source.side
        and p.order == "attack" and impact.target.living and e.aimed and pool > 0
        and impact.kind == "melee" and own.leader.hero >= 0 then
        r.leech = spell.animate
        local rate = own.power + (if damage >= pool and earth == 5 then 15 else 0)
        local missing = math.max(0, impact.source.maximum - impact.source.hp)
        r.healing = math.min(missing, pool, A.percent(damage, rate))
        if r.healing > 0 then
            A.tell(fx.notes, text.animateDrain({health = r.healing}))
            A.tell(fx.sounds, "ANIMDEAD.wav")
            r.healingShown = 74
        end
    end
    if visible then
        if plain and order and cast.battle[49] and actor[49] ~= 0 and water >= 4
            and marks[spell.mirth] == hit.battle.round + 2 then
            damage = A.percent(damage, own.power // 2 + (if water == 5 then 110 else 100))
            r.consume[0] = spell.mirth
        end
        if melee and aimMarks[spell.fireShield] > 0 and e.aimSpells.turns[spell.fireShield] > 0
            and e.aim.unit ~= C.creature.fireElemental and e.aim.side >= 0 and e.formation.room then
            local team = hit.teams[e.aim.side]
            local fire = rank(team, skill.fireMagic)
            local rate = math.min(if fire == 5 then 65 else 50, team.power // 2 + (if fire == 5 then 20 else 10))
            if fire >= 4 and A.chance(rate) and team.power > 0 then
                for dir = 0, #e.formation.spaces - 1 do
                    local space = e.formation.spaces[dir]
                    if space.open then
                        r.summon = spell.fireShield
                        r.arrival.unit = C.creature.fireElemental
                        r.arrival.count = math.min(team.power, 1000)
                        r.arrival.hex = space.hex
                        r.sound = "SUMNELM.wav"
                        break
                    end
                end
            end
        end
        if shot and p.order == "shoot" and against.battle[28] and victim[28] ~= 0 and airGuard >= 4
            and A.chance(foe.power // 10 + (if airGuard == 5 then 8 else 5)) then
            avoid()
        end
    end
    if plain and cast.round[41] and marks[spell.bless] > 0 and actor[41] ~= 0 and own.leader.hero >= 0 and own.mana > 0 then
        damage = A.amount(damage + own.mana)
        r.consume[1] = spell.bless
    end
    if shot and p.order == "shoot" and air >= 4 and actor[44] ~= 0 and marks[spell.precision] > 0 then
        A.show(fx.shown, 53)
        r.scatter = spell.precision
        r.splash = A.percent(damage, own.power // 5 + 20)
    end
    if reply and direct and melee then
        if p.order == "attack" and victim[56] ~= 0 and fireGuard >= 4
            and A.chance(foe.power // 5 + (if fireGuard == 5 then 30 else 20)) then
            avoid()
        end
        if cast.battle[58] and air >= 4 and actor[58] ~= 0 and p.source.rank[58] >= 3 then
            damage = A.percent(damage, own.power // 3 + (if air == 5 then 120 else 110))
        end
    end
    if melee and not impact.ranged then
        r.reflection.write = true
        r.reflection.value = math.min(damage, impact.target.hp)
        r.reflectSpell = spell.fireShield
    end
    if plain and order then
        if against.earth then damage = A.percent(damage, 95) end
        if cast.water then damage = A.percent(damage, 105) end
    end
    if mark ~= event.targetMark then writeMark(result, mark) end
    result.damage = damage
end

local function damage(e: E.BattleDamage, r: E.BattleDamageResult)
    local step = e.hit.step
    if step == "ward" then
        ward(e, r)
    elseif step == "correction" then
        r.damage = Hits.spellHit(e.hit, r.damage, r)
    elseif step == "shield" then
        reflection(e.hit, r)
    elseif step == "burn" then
        r.damage = A.amount(r.damage + e.hit.school.accumulated)
        r.cue.message = T.advanced_classes.magic.burningDamage({damage = r.damage})
    elseif step == "reaction" then
        reaction(e, r)
    elseif step == "secondary" then
        Hits.machineDamage(e, r)
    end
end

return table.freeze({damage = damage})
