--!strict
-- What the classes of two heroes and the officers make of the damage of a
-- spell, and how well a stack resists one.
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local T = require("../api/text")
local W = require("../api/world")
local A = require("./class_traits")
local Careers = require("./careers")
local Field = require("./class_field")
local Magic = require("./class_magic")
local Reaction = require("./class_reaction")
local Records = require("./class_records")
local words, battleText = T.advanced_classes.magic, T.advanced_classes.battle
local spell, skill, trait, kept, percent = C.spell, C.skill, C.trait, Field.kept, A.percent
local ui = W.ui
type Head = Field.Head

local forces = {20, 20, 30, 60, 100, 200}
local factors = {75, 90, 100, 140, 75, 70, 50, 70, 75, 60, 60, 100}
local surcharge = {1, 2, 3, 15, 12, 5, 5, 7, 7, 9, 9, 15}
local golemRates: {[C.Creature]: number} = {[32] = 60, [33] = 40, [116] = 20, [117] = 5}

local function commanderDamage(h: Records.Adventurer, o: Records.Officer, mana: number, multiplier: number,
    id: C.Spell, unit: C.Creature, guard: Records.Adventurer?, live: boolean)
    local factor = factors[id - 14] or 0
    local cost = o.magic + (surcharge[id - 14] or 0)
    local damage = forces[o.magic + 1] + o.level * (1 + Magic.thresholds(o.level, {21, 31, 41, 46, 51}))
    damage = percent(damage, 100 + 10 * h.career.skills[skill.sorcery])
    damage = percent(damage, multiplier + o.traits[5] - 100 + o.level)
    damage = percent(damage, factor)
    if mana < cost then damage = damage // 2 end
    damage = percent(damage, golemRates[unit] or 100)
    if guard then
        local resistance = A.rankValue(skill.magicResistance, guard.career.skills[skill.magicResistance])
        damage = Reaction.protected(percent(damage, 100 - resistance), guard)
        if live then
            if guard.worn[C.item.garnitureOfInterference] then resistance += 10 end
            if guard.worn[C.item.surcoatOfCounterpoise] then resistance += 15 end
            if guard.worn[C.item.bootsOfPolarity] then resistance += 20 end
            if A.chance(resistance) then damage = 0 end
        end
    end
    return {damage = damage, cost = cost, factor = factor}
end

local function weekDamage(damage: number, week: C.MagicWeek, own: Head, id: C.Spell, live: boolean): number
    if week == 36 then damage = A.amount(damage + own.hero.mana) end
    if week == 8 and live then own.hero.mana = math.min(32767, own.hero.mana + 3) end
    local mask, skills = Magic.school(id), own.leader.career.skills
    if (mask == 4 and (week == 3 or week == 16)) or (mask == 2 and (week == 4 or week == 18))
        or (mask == 1 and (week == 2 or week == 14)) or (mask == 8 and (week == 1 or week == 12)) then
        damage = percent(damage, 125)
    end
    if week == 7 then damage = percent(damage, 75) end
    if week == 10 then damage = percent(damage, 110) end
    if week == 42 then damage = percent(damage, 120) end
    if week == 43 then
        local rate = 100
        for id = skill.schoolOfFireMagic, skill.schoolOfEarthMagic do
            if skills[id] > 0 then rate += 5 end
        end
        damage = percent(damage, rate)
    end
    if week == 45 then damage = percent(damage, 100 + own.leader.level) end
    if id == spell.magicBolt then
        local multiplier = if week == 9 then 2 elseif week == 13 then 3 elseif week == 15 then 5 else 1
        damage = A.amount(damage * multiplier)
    end
    if week == 11 and id == spell.decay then damage = percent(damage, 130) end
    if (week == 17 and id == spell.lightningBolt) or (week == 19 and id == spell.iceRay) or (week == 21 and id == spell.spontaneousCombustion) then
        damage = percent(damage, if live then G.roll(120, 200) else 160)
    end
    return damage
end

-- A mine or a wall of fire on the way of a stack whose enemy masters fire.
local function trapDamage(battle: W.Battle, d: W.Stack, id: C.Spell, damage: number, foe: Head): number
    local a = battle.active
    if not a then return damage end
    if id == spell.landMine then
        if a.speed > 3 then
            local loss = if a.tier <= 4 then G.roll(1, 2) elseif a.tier == 5 then G.roll(1, 3) else G.roll(2, 5)
            a.speed -= math.min(a.speed - 3, loss)
            ui:log(words.mineSlows())
        end
        if kept.mines:on(0) and G.roll(0, 7) == 0 then
            kept.mines:set(0, kept.mines:get(0) - 1)
            damage = A.amount(damage + percent(A.amount(a.count * a.health), foe.power // 2 + 10) + 1500)
            Field.cue(battle, d, {text = words.secondMine(), sound = "ExplosionMine.wav", effect = C.effect.fireblast})
        end
    elseif id == spell.fireWall and damage > 0 and a == d then
        local wall = d:effect(spell.fireWall)
        if wall > 0 and damage > 10 then
            d:affect(spell.fireWall, 15, 3)
            damage = A.amount(damage * (if wall > 5 then 4 else 2))
            Field.cue(battle, d, if wall > 5 then {sound = "FIREBALL.wav", effect = C.effect.fireblast}
                else {sound = "ExplosionMine.wav", effect = C.effect.spontaneousCombustion})
        elseif wall == 0 then
            d:affect(spell.fireWall, 5, 3)
        end
    end
    return damage
end

-- What a Master or Grandmaster of a school leaves in a stack that was hit.
local function masteryEffects(battle: W.Battle, own: Head, d: W.Stack, id: C.Spell, damage: number)
    local skills = own.leader.career.skills
    local fire, air, water, earth = skills[skill.schoolOfFireMagic], skills[skill.schoolOfAirMagic], skills[skill.schoolOfWaterMagic], skills[skill.schoolOfEarthMagic]
    if id == spell.magicBolt and math.max(fire, air, water, earth) >= 4 then
        kept.arrow:set(own.side, Field.goal:get(battle))
    end
    if not own.leader.human or battle.automatic then return end
    if id == spell.spontaneousCombustion or id == spell.fireblast then Field.fire:set(battle, damage // (if fire == 5 then 2 else 3)) end
    if (id == spell.iceRay or id == spell.frostRing) and water >= 4 then
        d.speed -= math.clamp(d.speed - 3, 0, if water == 5 then 2 else 1)
        ui:log(words.iceSlows())
    elseif (id == spell.decay or id == spell.meteorShower) and earth >= 4 then
        d.defense -= math.clamp(d.defense, 0, if earth == 5 then 4 else 2)
        ui:log(words.earthBreaksArmor())
    elseif (id == spell.spontaneousCombustion or id == spell.fireblast) and fire >= 4 then
        Reaction.ignite(battle, d, 0)
        ui:log(words.targetBurns())
    elseif A.oneOf(id, {spell.lightningBolt, spell.chainLightning, spell.titansLightningBolt}) and air >= 4 then
        d:affect(spell.chainLightning, 2, 3)
        ui:log(words.targetShocked())
    end
end

-- The preview has no real order. Only a live hit rolls for critical damage,
-- charges mana, leaves an influence or awards the commander credit.
local function damage(e: E.Damaging, r: E.DamagingResult)
    local battle, d, id, live = e.battle, e.target, e.spell, not e.estimate
    if id >= 70 then return end
    local side, amount = battle.control, r.amount
    local own, foe = Field.head(battle, side), Field.head(battle, 1 - side)
    local home = if d.side == side then own else foe
    local order = Field.current(battle)
    if not live then order = if e.source then "cast" elseif e.hero and battle:human(side) then "hero" else "none" end
    local a = if live then battle.active else e.source
    local cast, officer, reduced = order == "hero" and id >= 10, Magic.officer(d.creature), false
    local function critical(o: Records.Officer)
        return Magic.critical(assert(own).leader, if foe then foe.leader else nil, o, W.game.magicWeek,
            d:effect(spell.chainLightning) > 0)
    end
    if cast then
        if live and own and id <= spell.firestorm then
            kept.hitSpell:set(side, id)
            kept.hitStack:set(side, d.id)
        end
        if own and kept.boosted:on(side) then amount = percent(amount, 125) end
        if foe and not officer then
            amount -= percent(amount, A.rankValue(skill.magicResistance, foe.leader.career.skills[skill.magicResistance]))
        end
        if foe and foe.leader.career.path == A.path.mage and amount > 1 then amount = percent(amount, 80) end
    end
    if own and live and kept.opened:get(side) == id and own.leader.career.path == A.path.battlemage then amount = A.amount(amount * 3) end
    if order == "cast" and a and Magic.officer(a.creature) and own then
        local trainer, o, aim = A.enabled(A.choice.spellTrainer), Field.chief(battle, own), battle:stack(Field.goal:get(battle))
        local function upgrade(of: C.Spell): number
            return if trainer then math.clamp(Careers.mastery(of):get(own.hero), 0, 1000) else 0
        end
        local power, gold = Field.power(side, own.hero), kept.gold:get(side)
        -- A Brute values the army it aimed at even if the spell hits another stack.
        if live and (a.creature - C.creature.paladinA) % 9 == 5 and gold < 1000000 and aim and aim.alive then
            local owner = if aim.side == side then own else foe
            local arrow = Magic.share(own.leader, spell.magicBolt, power, upgrade(spell.magicBolt))
            local shot = commanderDamage(own.leader, o, own.hero.mana, arrow, spell.magicBolt, aim.creature,
                if owner then owner.leader else nil, true)
            local gain = math.min(1000000 - gold, percent(math.min(aim.life, shot.damage), o.traits[6]))
            if gain > 0 then
                kept.gold:set(side, gold + gain)
                ui:log(battleText.bruteGold({gold = gain}))
            end
        end
        local attack = commanderDamage(own.leader, o, own.hero.mana, Magic.share(own.leader, id, power, upgrade(id)), id, d.creature,
            if home then home.leader else nil, live)
        amount = attack.damage
        reduced = true
        if live and not kept.paid:on(side) then
            kept.paid:set(side, 1)
            own.hero.mana = math.max(0, own.hero.mana - attack.cost)
        end
        if live and side ~= d.side then
            local odds = critical(o)
            local chance = odds.chance
            if o.master and o.path == 4 then chance += 15 end
            if o.inherited == 4 then chance += 15 end
            if o.master and o.path == 14 then chance += 10 end
            if A.chance(chance) then
                amount = percent(amount, odds.power)
                d:show(C.effect.poof)
            end
        end
    end
    if live and cast and own and amount > 0 then
        local total = Careers.one("spellDamage")
        total:set(own.hero, math.min(2147483647, total:get(own.hero) + math.min(amount, d.life)))
        if own.leader.human and side ~= d.side then
            local odds = critical(Field.chief(battle, own))
            if A.chance(odds.chance) then
                amount = percent(amount, if id >= spell.deathRipple and id <= spell.firestorm then odds.power - 25 else odds.power)
                d:show(C.effect.poof)
            end
        end
    end
    if officer and home then
        amount = percent(e.base, 100 - A.officerProtection(Field.chief(battle, home), home.leader.career.skills[skill.magicResistance]))
        reduced = false
    end
    if not reduced and home and (id == spell.landMine or id == spell.fireWall or Magic.bolt(id)) then
        amount = Reaction.protected(amount, home.leader)
    end
    if live and foe and foe.leader.career.skills[skill.schoolOfFireMagic] >= 4 and not battle.quick and (order == "move" or order == "attack") then
        amount = trapDamage(battle, d, id, amount, foe)
    end
    if cast and own then
        if live and amount > 0 and not battle.quick then masteryEffects(battle, own, d, id, amount) end
        amount = weekDamage(amount, W.game.magicWeek, own, id, live)
        if amount > 0 and Field.machine(d.creature) and Magic.bolt(id) then
            local ward, hardened = Careers.machine[22]:get(own.hero), Careers.resistance
            if live and ward == 3 and hardened:get(own.hero) < own.leader.level and amount > d.health then
                hardened:set(own.hero, hardened:get(own.hero) + 1)
                ui:log(battleText.machineEfficiency({hero = own.hero.name}))
            end
            if home and Careers.machine[22]:on(home.hero) then amount = amount // 2 end
        end
    end
    r.amount = A.amount(amount)
end

-- Adjacent hexes for the Ammo Cart, Ballista and First Aid Tent. A stack
-- beside two machines receives the resistance bonus from both.
local adjacent: {[C.Side]: {{C.Hex}}} = {
    [0] = {{1, 19, 35}, {35, 53, 69}, {137, 155, 171}},
    [1] = {{14, 15, 31, 48, 49}, {49, 48, 65, 82, 83}, {151, 150, 167, 184, 185}},
}
local posts: {[C.Side]: {C.Hex}} = {[0] = {18, 51, 153}, [1] = {32, 67, 169}}
local machines = {C.creature.ammoCart, C.creature.ballista, C.creature.firstAidTent}

-- The percentage of spells that fail in the end.
local function resistance(e: E.StackNumber, r: E.StackNumberResult)
    local battle, d, chance = e.battle, e.stack, r.value
    local home, foe = Field.head(battle, d.side), Field.head(battle, 1 - d.side)
    if foe and not e.friendly and not Field.engine(d.creature) and (e.spell ~= spell.forgetfulness or d:is(trait.shootingArmy)) then
        chance = math.max(0, chance - Magic.piercing(foe.leader))
    end
    if home and not e.friendly then
        local worn, career = home.leader.worn, home.leader.career
        if battle.round <= 1 and career.path == A.path.hunter then chance += 50 end
        if Magic.officer(d.creature) then chance += Field.chief(battle, home).dwarf end
        for id = C.item.garnitureOfInterference, C.item.bootsOfPolarity do
            if worn[id] then chance += 5 end
        end
        if worn[C.item.stoicWatchman] then chance += 10 end
        if career.skills[skill.schoolOfWaterMagic] >= 4 then
            -- Every living stack on this side can sustain the Anti-Magic bonus.
            for _, stack in ipairs(battle:stacks(d.side)) do
                if stack.alive and stack:effect(spell.antiMagic) > 0 then
                    chance += 15
                    break
                end
            end
        end
        local aura = Careers.machine[23]:get(home.hero)
        if aura > 0 then
            for i, hexes in ipairs(adjacent[d.side]) do
                local post = battle:at(posts[d.side][i])
                if post and post.creature == machines[i] and A.oneOf(d.hex, hexes) then chance += 5 + 5 * aura end
            end
        end
    end
    if home and Field.machine(d.creature) and Magic.bolt(e.spell) and Careers.machine[22]:get(home.hero) >= 2 then chance = 100 end
    r.value = math.clamp(chance, 0, 100)
end

return table.freeze({
    damage = damage, resistance = resistance, commanderDamage = commanderDamage, protectedDamage = Reaction.protected,
})
