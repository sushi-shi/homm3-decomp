--!strict
-- The damage of a blow or a shot between the classes of two heroes and their
-- officers, in the order in which it is worked out:
--
--     weigh      what the striker's equipment and class add, also in forecasts
--     impact     luck, criticals, wards, stolen life and what a hit leaves
--     reaction   the spells of a Master or Grandmaster on both stacks
--     machine    a Ballista, a cart full of oil and a trapped machine
--     finish     what an officer turns aside, takes over or spreads
local C = require("../api/catalog")
local Combat = require("../api/combat")
local E = require("../api/events")
local G = require("../api/game")
local Hex = require("../api/hex")
local T = require("../api/text")
local W = require("../api/world")
local A = require("./class_traits")
local Ballista = require("./class_ballista")
local Careers = require("./careers")
local Commanders = require("./commanders")
local Field = require("./class_field")
local Magic = require("./class_magic")
local Officers = require("./career_officers")
local Reaction = require("./class_reaction")
local Spells = require("./officer_spells")
local Records = require("./class_records")
local text, trait, kept, mark, percent = T.advanced_classes.battle, C.trait, Field.kept, Field.mark, A.percent
local role, passive = Records.role, Records.passive
local ui = W.ui

export type Blow = Reaction.Blow

local function mastery(o: Records.Officer, path: Records.Role): boolean
    return (o.path == path and o.master) or o.inherited == path
end

-- The gift of a faction works for its own officer and as a second passive.
local function gift(unit: C.Creature, o: Records.Officer, town: Records.Passive): boolean
    return (unit - C.creature.paladinA) % 9 == town or bit32.btest(o.second, bit32.lshift(1, town))
end

local clouds = table.freeze({C.creature.lich, C.creature.powerLich, C.creature.dracolich})
local function kindOf(e: E.Damaging, source: W.Stack): Reaction.Kind
    if e.ranged then
        return if source.creature == C.creature.magog then "fireball"
            elseif table.find(clouds, source.creature) then "cloud" else "shot"
    end
    return if source:is(trait.multiHeaded) then "around" elseif e.beside then "behind" else "melee"
end

-- What strengthens a striker before anything that needs a real blow. Only a
-- live hit can spend the Hardened Shield.
local function weigh(b: Blow, amount: number): number
    local e, a, d, x, y, holder = b.event, b.source, b.target, b.own, b.foe, b.holder
    local constant, live = e.base, not e.estimate
    if live and amount > 1 and y and not kept.softened:on(d.side) and y.leader.worn[C.item.hardenedShield] then
        d:show(C.effect.partialBlock)
        kept.softened:set(d.side, 1)
        ui:log(text.hardenedShield())
        amount = amount // 2
    end
    if amount > 0 and y and y.leader.worn[C.item.mithrilMail] and d.tier == 1 then
        amount = math.max(1, amount - constant // 2)
    end
    if amount > 0 and holder then
        local worn = holder.leader.worn
        if worn[C.item.swordOfSharpness] and d.health >= 500 then amount = A.amount(amount + constant // 4) end
        if worn[C.item.dragonEyeRing] and d:is(trait.dragon) then amount = A.amount(amount + constant // 4) end
    end
    if not x then return amount end
    if a.creature == C.creature.ballista and e.ranged then amount = percent(amount, kept.efficiency:get(a.side)) end
    local o, h, officer = x.officer, x.leader, Magic.officer(a.creature)
    if live and officer and Commanders.leads(a) and gift(a.creature, o, passive.skeletons) then
        kept.prey:set(a.side, d.id)
        kept.herd:set(a.side, d.count)
        kept.souls:set(a.side, o.traits[Records.trait.passive])
        kept.shooting:set(a.side, if e.ranged then 1 else 0)
    end
    if officer then
        if (o.path == role.dragonslayer and d.tier >= 7) or (o.path == role.paladin and not d:is(trait.alive)) then
            amount = percent(amount, 110 + 2 * o.kills)
        end
        if o.path == role.sniper then
            local share = math.min(50, 7 + o.kills // 7)
            amount = A.amount(amount + d.count * d.health * share // (if d.health > 5000 then 200 else 100))
        end
        if o.path == role.lancer then
            amount = percent(amount, 100 + Officers.distance:get(a.side) * math.min(5, o.kills // 50 + 1))
        end
    end
    local extra = 0
    if not e.ranged and Spells.charged(a, C.spell.bloodLust) then
        extra += (50 + d.count * d.health // 50 + o.magic * o.level * 3) * o.traits[Records.trait.spell] // 100
    end
    if h.career.path == A.path.explorer and h.career.level == C.mastery.grandmaster then extra += a.count end
    if e.ranged then
        if h.worn[C.item.bowOfElvenCherrywood] then extra += 4 * h.level end
    else
        if d:is(trait.alive) and h.worn[C.item.blackshardOfTheDeadKnight] then extra += 2 * h.level + 25 end
        if d:is(trait.undead) and h.worn[C.item.greaterGnollsFlail] then extra += 2 * h.level + 30 end
    end
    local pieces = A.count(A.sets.Devil, h.worn)
    if pieces >= 3 then extra += 50 end
    if pieces >= 4 then extra += 100 end
    return A.amount(amount + extra)
end

local function absorb(b: Blow, amount: number)
    if amount >= b.amount then
        ui:sound("CRUSDFND.wav")
        b.amount = 0
        b.blocked = true
    else
        b.amount -= amount
    end
end

-- A controlled attacker still earns its own commander rewards, but the mana
-- gain goes to the hero whose order opened the attack.
local function rewards(b: Blow, own: Field.Team)
    local a, acting, o = b.source, b.acting, own.officer
    local dealt = math.min(b.amount, b.target.life)
    if acting and gift(a.creature, acting.officer, passive.mana) then
        local level = acting.officer.level
        local base = if level >= 50 then 6 elseif level >= 35 then 4 elseif level >= 20 then 3 else 2
        local room = math.min(acting.hero.maxMana, 32767) - acting.hero.mana
        local gain = math.min(percent(base, acting.officer.traits[Records.trait.passive]), room)
        if gain > 0 then acting.hero.mana += gain end
    end
    if dealt <= 0 then return end
    local gold, experience = kept.gold:get(a.side), kept.experience:get(a.side)
    if gift(a.creature, o, passive.gold) and gold < 1000000 then
        local found = percent(dealt, 80)
        if b.kind == "around" then found = percent(found, 80) end
        kept.gold:set(a.side, math.min(1000000, gold + percent(found, o.traits[Records.trait.passive])))
    end
    if gift(a.creature, o, passive.experience) and experience < 10000000 then
        local base = if b.event.ranged then dealt // 2 else dealt
        kept.experience:set(a.side, experience + A.amount(
            base * (200 + 5 * o.level) * o.traits[Records.trait.passive] // 10000, 10000000 - experience))
    end
end

local function impact(b: Blow)
    local battle, a, d, x, y = b.battle, b.source, b.target, b.own, b.foe
    local usual, fought, kind = b.usual, b.fought, b.kind
    local attack = not b.event.ranged and fought
    local summoned, officer = d:is(trait.summoned), Magic.officer(a.creature)
    local luck = mark.fortune:get(a)
    if luck ~= 0 and fought then
        -- A shot has shown its luck already.
        if not b.event.ranged then Reaction.showFortune(a, luck) end
        b.amount = if luck < 0 then math.max(1, b.amount // 2) else percent(b.amount, luck)
    end
    if kind == "behind" then return end
    if usual and attack and b.answer and y and bit32.btest(y.leader.career.path, A.path.warrior)
        and y.leader.career.level == C.mastery.grandmaster then
        b.amount = b.amount // 2
        ui:sound("CRUSDFND.wav")
    end
    if usual and attack and x then
        local odds = Magic.physicalCritical(x.leader)
        if A.chance(odds.chance) then
            local extra = percent(b.amount, odds.power) - b.amount
            if extra > 0 then
                b.amount += extra
                ui:sound("slayer.wav")
                ui:log(text.criticalHit({damage = extra}))
            end
        end
    end
    if usual and fought and y and not summoned and y.leader.career.path == A.path.druid
        and y.leader.career.level >= C.mastery.master then
        absorb(b, 4 * y.leader.level)
    end
    if usual and Spells.charged(d, C.spell.shield) and not summoned then
        local guard = if y then y.officer else nil
        if guard then
            absorb(b, percent(50 + d.count * d.health // 100 + guard.magic * guard.level * 2,
                guard.traits[Records.trait.spell]))
        end
        Spells.charge:set(d, 0)
    end
    if usual and kind ~= "shot" and Spells.charged(a, C.spell.bloodLust) and x then Spells.charge:set(a, 0) end
    if usual and fought and officer and x then rewards(b, x) end
    if kind == "fireball" and b.event.beside and battle.control == d.side then b.blocked = true end

    -- Rewards come before the remaining artifact defenses and the dodge.
    if usual and fought and y and not summoned and y.leader.worn[C.item.blankShield] then absorb(b, 50) end
    if usual and fought and x and not battle.quick then
        local worn = x.leader.worn
        if worn[C.item.pendantOfHoliness] and not d:is(trait.undead) and d:effect(C.spell.curse) < 3 and A.chance(20) then
            ui:sound("CURSE.wav")
            d:show(C.effect.curse)
            d:affect(C.spell.curse, 2, C.mastery.expert)
        end
        if worn[C.item.pendantOfFreeWill] and not d:is(trait.immuneToMindSpells)
            and G.roll(0, if b.event.ranged then 180 else 130) <= 6 then
            ui:sound("HYPNOTIZ.wav")
            d:show(C.effect.hypnotize)
            d:affect(C.spell.hypnotize, 1, C.mastery.expert)
        end
    end
    if y and not Magic.officer(d.creature) and not Field.engine(d.creature) and not summoned then
        local worn = y.leader.worn
        if b.event.ranged and fought and worn[C.item.armorOfWonder] then absorb(b, 2 * y.leader.level + 5) end
        if attack and kind == "melee" and worn[C.item.breastplateOfPetrifiedWood] then absorb(b, 2 * y.leader.level) end
        if attack and kind == "melee" and worn[C.item.targOfTheRampagingOgre] and b.amount > 1 and A.chance(8) then
            b.amount = b.amount // 2
            ui:sound("CRUSDFND.wav")
        end
    end
    if kind == "melee" and attack and not battle.quick and x and not d:is(trait.immuneToFireSpells) and not A.fireproof(d.creature) then
        local worn = x.leader.worn
        local pieces, ward = A.count(A.sets.Dragon, worn), d:effect(C.spell.protectionFromFire)
        if ward == 0 and worn[C.item.redDragonFlameTongue] and A.chance(50) then
            local fire = G.roll(5, 105) + 2 * x.leader.level
            if pieces >= 4 then fire += 50 end
            if pieces >= 5 then fire += 100 end
            b.amount = A.amount(b.amount + fire * (if worn[C.item.orbOfTempestuousFire] then 2 else 1))
        end
        if (ward == 0 or d:effectRank(C.spell.protectionFromFire) ~= C.mastery.expert) and pieces == 6
            and b.amount >= 4 then
            Reaction.ignite(battle, d, b.amount // 4)
        end
    end
    if usual and fought and y then
        local worn = y.leader.worn
        local evade = (if worn[C.item.necklaceOfSwiftness] then 3 else 0) + (if worn[C.item.ringOfTheWayfarer] then 3 else 0)
        if evade == 6 and worn[C.item.capeOfVelocity] then evade = 10 end
        if A.chance(evade) then
            ui:sound("AIRSHELD.wav")
            b.amount = 0
            b.blocked = true
            ui:log(text.dodge())
        end
    end
    if (kind == "melee" or kind == "around") and b.amount > 0 and d:is(trait.alive)
        and not A.oneOf(a.creature, {C.creature.nosferatu, C.creature.bloodDragon, C.creature.ghost}) then
        local rate = 0
        if b.holder then
            local worn = b.holder.leader.worn
            if worn[C.item.vampiresCowl] then
                rate = if worn[C.item.amuletOfTheUndertaker] and worn[C.item.deadMansBoots] then 5 else 1
            end
        end
        if officer and x and x.officer.path == role.vampire then rate += 25 end
        mark.drained:set(a, mark.drained:get(a) + percent(b.amount, rate))
    end
    if kind == "around" and officer and b.event.beside then
        local rate = if b.holder and b.holder.leader.hero == C.hero.vey then 2 * b.holder.leader.level + 73 else 50
        local scaled = percent(b.amount, rate)
        if scaled > 0 then b.amount = scaled end
    end
    if not (usual and fought and officer and x) then return end
    if mastery(x.officer, role.defender) and A.chance(50) then
        local cut = G.roll(1, 2)
        d.speed -= math.clamp(d.speed - 3, 0, cut)
        d.attack -= math.clamp(d.attack - 1, 0, cut)
    end
    local chance = Officers.chance:get(a.side)
    if chance == 0 then chance = 100 end
    if x.officer.path == role.prospector and b.amount > 0 and A.chance(chance) then
        local resource = G.roll(C.resource.wood, C.resource.gems)
        local found = percent(G.roll(1, 2) + (if x.officer.master then 1 else 0), 100 + x.officer.kills)
        local finder = battle:player(a.side)
        if finder then
            finder:give(resource, found)
            local total = Careers.goods(resource)
            total:set(finder, math.min(2147483647, total:get(finder) + found))
        end
        Officers.chance:set(a.side, math.max(20, chance - 10))
        ui:log(text.prospector())
    end
end

-- An Avenger near its troops takes their blows.
local function protect(b: Blow, own: Field.Team)
    local d, o = b.target, own.officer
    local guard = Commanders.stack(b.battle, d.side)
    if o.path ~= role.avenger or not guard or guard == d or not guard.alive
        or Hex.distance(d.front, guard.front) > 2 then return end
    local taken = math.min(guard.life, percent(b.amount, math.max(10, 95 - o.kills // 4)))
    if taken == guard.life and o.master and not kept.rescued:on(d.side) then
        kept.rescued:set(d.side, 1)
        taken -= 1
        ui:log(text.avengerSurvives())
    end
    b.amount = 1
    ui:log(text.avengerDamage({damage = taken}))
    if taken > 0 then guard:lose(taken, C.effect.none) end
end

local function finish(b: Blow)
    if not b.usual then return end
    local battle, a, d, x, y = b.battle, b.source, b.target, b.own, b.foe
    local officer, victim, attack = Magic.officer(a.creature), Magic.officer(d.creature), not b.event.ranged
    if b.fought and victim and y and Commanders.leads(d) then
        local c = Commanders.of(y.hero)
        if c and Commanders.has(c.abilities, Commanders.talent.block) then
            local bonus = if y.leader.hero == C.hero.torosar then y.leader.level // 2 else 0
            if A.chance(30 + bonus) then
                b.amount = percent(b.amount, math.max(5, 50 - bonus))
                ui:sound("CRUSDFND.wav")
                d:show(C.effect.officerBlock)
            end
        end
    end
    if b.fought and victim and y and a.tier >= 7 and y.officer.path == role.dragonslayer and y.officer.master then
        b.amount = b.amount // 2
    end
    -- A Sniper has one shot in each round.
    if b.kind == "shot" and b.fought and Commanders.leads(a) and x and x.officer.path == role.sniper then
        a.shots = 0
    end
    if b.answer and attack and b.fought and officer and x and x.officer.path == role.retaliator then
        b.amount = percent(b.amount, 105 + x.officer.kills)
    end
    if b.fought and y then protect(b, y) end
    if b.fought and victim and y and y.officer.path == role.scout and A.chance(A.dodge(d.speed)) then
        ui:sound("AIRSHELD.wav")
        b.amount = 0
        b.blocked = true
    end
    if b.kind == "shot" and b.fought and not b.answer and officer and x and x.officer.path == role.lich
        and b.amount > 0 then
        local splash = percent(b.amount // 2, 110 + x.officer.kills)
        battle:showAt(C.effect.deathCloud, d.front)
        for _, stack in ipairs(Reaction.beside(battle, d, d.side)) do
            if stack:is(trait.alive) and splash > 0 then stack:lose(math.min(splash, stack.life), C.effect.none) end
        end
    end
end

-- A forecast asks for every stack that somebody points at. Most of them have
-- nothing to do with these artifacts.
local function concerns(e: E.Damaging, a: W.Stack, d: W.Stack): boolean
    local own, foe, holder = a.owner, d.owner, a.hero
    local item = C.item
    return (own ~= nil and e.ranged and a.creature == C.creature.ballista)
        or (holder ~= nil and (holder:wears(item.swordOfSharpness) or holder:wears(item.dragonEyeRing)))
        or (foe ~= nil and d.tier == 1 and foe:wears(item.mithrilMail))
end

local function damage(e: E.Damaging, r: E.DamagingResult)
    local a, d, battle = e.source, e.target, e.battle
    if not a or (e.estimate and not concerns(e, a, d)) then return end
    local kind, teams = kindOf(e, a), {[0] = Field.team(battle, C.side.attacker), Field.team(battle, C.side.defender)}
    -- The volley before the first round is no order of a stack.
    local fought = not kept.opening:on(a.side)
    local b: Blow = {
        battle = battle, event = e, source = a, target = d, kind = kind, amount = r.amount, blocked = false,
        own = teams[a.side], foe = teams[d.side], acting = teams[battle.control], holder = teams[a.control],
        rival = teams[Combat.enemy(a.side)],
        usual = kind == "melee" or kind == "shot" or kind == "around", fought = fought,
        reply = e.role == "reply" or e.role == "extra",
        answer = fought and not e.ranged and (e.role == "reply" or (e.role == "extra" and a.id ~= Field.actor:get(battle))),
    }
    b.amount = weigh(b, b.amount)
    if not e.estimate then
        impact(b)
        if kind ~= "behind" then Reaction.react(b) end
        if a.alive and d.alive then Ballista.shoot(b) end
        finish(b)
        r.blocked = r.blocked or b.blocked
    end
    r.amount = b.amount
end

return table.freeze({damage = damage, gift = gift, mastery = mastery})
