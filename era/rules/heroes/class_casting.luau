--!strict
-- A hero of the advanced classes casts in battle. One spell passes through
-- these steps:
--
--     Aiming       an offer of more power, then what training makes of it
--     SpellNumber  effect and strength of the spell table while it is cast
--     SpellCast    the enemy may learn it
--     Ordered      lessons, and another spell from a career, tomes or the week
local C = require("../api/catalog")
local Combat = require("../api/combat")
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local A = require("./class_traits")
local Book = require("./class_spell_table")
local Careers = require("./careers")
local Commanders = require("./commanders")
local Gear = require("./career_gear")
local Facts = require("./class_facts")
local Field = require("./class_field")
local Magic = require("./class_magic")
local Power = require("./class_spell_power")
local Records = require("./class_records")
local Spells = require("./hero_spells")
local Kinds = require("./skill_kinds")
local spell, skill, kept, words = C.spell, C.skill, Field.kept, T.advanced_classes.magic
local game, ui = W.game, W.ui
local weeks = C.magicWeek
type Team = Field.Team

local fields, tally = Field.ledger()
-- What is left of a hero's extra spells in this battle.
local force = table.freeze({
    weekSchool = tally("force.weekSchool") :: State.Saved<C.Side, C.School>,
    hastened = tally("force.hastened") :: Field.Flag, slowed = tally("force.slowed") :: Field.Flag,
    master = tally("force.master"), special = tally("force.special"), expert = tally("force.expert"),
    tomes = tally("force.tomes"), week = tally("force.week"), grand = tally("force.grand"),
    -- The spells of this round, and what the battle has taught already.
    casts = tally("force.casts"), lessons = tally("force.lessons"), arrows = tally("force.arrows"),
    sorcery = tally("force.sorcery"), schools = tally("force.schools"),
})
-- What training adds to the present spell: its number, the power of the
-- hero, the whole army as target, a lesson and a repeat by the week.
local change = table.freeze({
    spell = tally("change.spell") :: State.Saved<C.Side, C.Spell>,
    effect = tally("change.effect"), force = tally("change.force"),
    mass = tally("change.mass") :: Field.Flag, lesson = tally("change.lesson") :: Field.Flag,
    elemental = tally("change.elemental") :: Field.Flag,
})

local function book(id: C.Spell): W.Spell return assert(game:spell(id)) end

-- What has been practised with a spell, and the rank that brought.
local function trained(hero: W.Hero, id: C.Spell): number
    return math.clamp(Careers.mastery(id):get(hero), 0, 1000)
end

-- What the class adds to the damage of a spell, before Sorcery and the orbs.
local function training(hero: W.Hero, h: Records.Adventurer, side: C.Side?, id: C.Spell, rank: C.Mastery): number
    if G.enabled("remagic") then return 0 end
    local upgrade = if A.enabled(A.choice.spellTrainer) then trained(hero, Book.trainingTrack(id)) else 0
    if id == spell.landMine then return 50 * upgrade end
    if id == spell.fireWall then return 35 * upgrade end
    if not Magic.bolt(id) then return 0 end
    local entry = Book.spells[id]
    local plain = h.primary[C.primary.power] * entry.power + entry.effect[rank + 1]
    local power = if side then Field.power(side, hero) else Facts.power(hero)
    return A.percent(plain, Magic.share(h, id, power, upgrade)) - plain
end

local function strengthOf(own: Team, boosted: boolean): number
    return Magic.strength(own.leader, own.officer, own.hero.mana, own.hero.maxMana, game.magicWeek, game.size, boosted)
end

local function specialtyLevel(hero: C.Hero): number
    local H = C.hero
    if A.oneOf(hero, {H.hester, H.clova, H.olema, H.ash, H.xsi, H.darkstorn, H.zubin, H.mirlanda, H.labetha}) then return 5 end
    if A.oneOf(hero, {H.adela, H.loynis, H.coronius, H.thane, H.astral, H.cyra, H.xarfax, H.terek, H.brissa}) then return 10 end
    if hero == H.alamar or hero == H.thunar then return 25 end
    return 0
end

local intervals: {[C.Spell]: number} = {
    [spell.fireWall] = 10, [spell.magicBolt] = 7, [spell.iceRay] = 8, [spell.lightningBolt] = 10, [spell.decay] = 16,
    [spell.chainLightning] = 15, [spell.frostRing] = 10, [spell.spontaneousCombustion] = 10, [spell.fireblast] = 13,
    [spell.meteorShower] = 12, [spell.deathRipple] = 15, [spell.resurrection] = 12, [spell.animateDead] = 12,
}
-- The spells whose specialist casts again in a battle, more often with the
-- level. Cure is not one of them: its specialist heals more instead.
local function winsCasts(id: C.Spell): boolean
    return id >= spell.fireWall and id <= spell.animateDead and id ~= spell.cure
end
-- For the weeks of repeatFire (37) to repeatAir (40).
local extraSchools: {C.School} = {C.school.fire, C.school.water, C.school.earth, C.school.air}
local openings: {[C.MagicWeek]: C.Spell} = {
    [weeks.blessed] = spell.bless, [weeks.bloodlust] = spell.bloodLust, [weeks.stoneSkin] = spell.toughSkin
}
local function restart(_e: E.BattleSetup, _: E.BattleSetupResult)
    Field.begin(fields)
end

local function setup(e: E.BattleSetup, _: E.BattleSetupResult)
    local battle, week = e.battle, game.magicWeek
    local played = Field.played(battle)
    for side = 0, 1 do
        if played and week >= weeks.repeatFire and week <= weeks.repeatAir then
            force.weekSchool:set(side, extraSchools[week - 36])
        end
        local own = Field.team(battle, side)
        if not own then continue end
        local h = own.leader
        if bit32.btest(h.career.path, A.path.mage) and h.career.level == C.mastery.master then
            force.master:set(side, 1)
        end
        local needed = specialtyLevel(h.hero)
        if needed > 0 and h.level >= needed then force.special:set(side, 1) end
        local id = h.spellSpecialty
        if winsCasts(id) and own.hero:knows(id) then
            force.expert:set(side, h.level // (intervals[id] or 1))
        end
        if not played then continue end
        local books = A.count(A.sets.Tomes, h.worn)
        if books == 4 or (books == 3 and A.chance(50)) then force.tomes:set(side, 1) end
        force.week:set(side, if week == weeks.extraCast then 1 elseif week == weeks.extraCasts then 2 else 0)
    end
    local opening = if played then openings[week] else nil
    if not opening then return end
    for side = 0, 1 do
        if not battle:hero(side) then continue end
        for _, stack in ipairs(battle:stacks(side)) do
            if stack.alive then stack:affect(opening, 99, C.mastery.expert) end
        end
    end
end

-- Some weeks lend a school or a little mana to those who go into battle.
-- For the weeks of freeFire (23) to freeWater (26).
local freeSchools: {C.School} = {C.school.fire, C.school.air, C.school.earth, C.school.water}
local function lend(e: E.HeroFights, _: E.HeroFightsResult)
    local week, hero = game.magicWeek, e.hero
    if not e.human then return end
    if week == weeks.startingMana then hero.mana = math.min(32767, hero.mana + 10) end
    if week < weeks.freeFire or week > weeks.freeWater then return end
    for id = 0, spell.lastCombatSpell do
        if id ~= spell.magicBolt and Magic.school(id) == freeSchools[week - 22] and not hero:canCast(id) then hero:lend(id) end
    end
end

local function round(e: E.RoundStarted, _: E.RoundStartedResult)
    for side = 0, 1 do
        for _, one in ipairs(Field.combatSpells) do
            if Field.closed[one]:on(side) then Field.closed[one]:set(side, 0) end
        end
        force.casts:set(side, 0)
        local own = Field.team(e.battle, side)
        if own then force.grand:set(side, if Magic.grandmage(own.leader) then 1 else 0) end
    end
end

-- A Battlemage strikes before anybody else on the own side acts. Drawing
-- from the full book range keeps the extra chance for Fireball and Ice Bolt.
local function open(e: E.StackReady, _: E.StackReadyResult)
    local battle, side = e.battle, e.stack.side
    if kept.opened:on(side) then return end
    local own = Field.team(battle, side)
    if not own or not own.leader.worn[C.item.spellbook] then return end
    kept.opened:set(side, Field.overture.over)
    if battle.quick or own.leader.career.path ~= A.path.battlemage then return end
    local id = 0
    for _ = 1, 49 do
        id = G.roll(spell.magicBolt, spell.meteorShower)
        if id == spell.chainLightning then id = spell.spontaneousCombustion elseif id == spell.frostRing then id = spell.iceRay end
        if own.hero:knows(id) then break end
        id = 0
    end
    if id == 0 then return end
    local targets: {W.Stack} = {}
    for i, stack in ipairs(battle:stacks(Combat.enemy(side))) do
        if i <= 7 and stack.alive and not Field.engine(stack.creature) then table.insert(targets, stack) end
    end
    if #targets == 0 then return end
    kept.opened:set(side, id)
    battle:castAsHero(side, id, targets[G.roll(1, #targets)].hex)
    kept.opened:set(side, Field.overture.over)
end

-- More power for the same spell once more, at its price.
local function offer(battle: W.Battle, own: Team, id: C.Spell)
    local h, player = own.leader, own.hero.owner
    if not player or not player.present or game.network or not A.oneOf(h.specialty, {skill.mysticism, skill.intelligence})
        or battle.automatic or battle.quick or not Spells.combat(id) then return end
    local direct = Spells.strike(id)
    local stat = Power.points(id)
    local calls = Spells.elemental(id)
    if not direct and not stat and not Power.reduction(id) and id ~= spell.backlash and not calls then return end
    local mask, row = Magic.school(id), book(id)
    local cost = row:mana(math.min(C.mastery.expert, h.career.skills[Magic.schoolSkill(mask)]))
    if cost <= 0 or 2 * cost >= own.hero.mana then return end
    local gain: number
    if direct then
        local rank = math.min(C.mastery.expert, Magic.bestSchool(h, id))
        local damage = h.primary[C.primary.power] * row.force + row:effect(rank) + training(own.hero, h, own.side, id, rank)
        damage = A.percent(damage, 100 + 10 * h.career.skills[skill.sorcery])
        if h.worn[Magic.orb(mask)] then damage = A.percent(damage, 125) end
        gain = damage // 4
    else
        local base, boosted = strengthOf(own, false), strengthOf(own, true)
        if calls then
            if G.enabled("remagic") then return end
            local upgrade = trained(own.hero, Book.trainingTrack(id))
            gain = Power.spiritHealth(h, id, boosted, upgrade) - Power.spiritHealth(h, id, base, upgrade)
        else
            gain = Power.scaling(h, id, boosted) - Power.scaling(h, id, base)
        end
    end
    if gain <= 0 then return end
    local prompt = if direct then words.boostDamage elseif calls then words.boostSummons
        elseif stat then words.boostPoints else words.boostPercent
    if not player:ask(prompt({mana = cost, gain = gain}), {C.picture.spell, id}) then return end
    kept.boosted:set(own.side, 1)
    own.hero.mana = math.max(0, own.hero.mana - cost)
end

-- The weeks of Haste and Slow reach a whole army once.
local function pace(battle: W.Battle, side: C.Side, bonus: number)
    for _, stack in ipairs(battle:stacks(side)) do
        if stack.alive and Combat.original(stack.creature) then
            stack.speed = math.clamp(stack.speed + bonus, if bonus < 0 then 2 else 1, 1000)
        end
    end
end

-- A spell that is on a stack already starts anew.
local function renew(battle: W.Battle, side: C.Side, id: C.Spell, rank: C.Mastery, target: W.Stack?)
    if rank < C.mastery.expert then
        if target and target:effect(id) > 0 then target:dispel(id) end
        return
    end
    local curse = A.oneOf(id, {spell.curse, spell.misfortune, spell.weakness, spell.sorrow, spell.muckAndMire})
    for _, stack in ipairs(battle:stacks(if curse then Combat.enemy(side) else side)) do
        if stack:effect(id) > 0 then stack:dispel(id) end
    end
end

local function begin(e: E.Aiming, r: E.AimingResult)
    local battle, id = e.battle, r.spell
    local side = battle.control
    kept.boosted:set(side, 0)
    kept.paid:set(side, 0)
    kept.hitSpell:set(side, 0)
    kept.arrow:set(side, 0)
    for _, field in ipairs({change.spell, change.effect, change.force, change.mass, change.lesson, change.elemental}) do
        field:set(side, 0)
    end
    if e.order ~= "spell" or battle.placement or not Spells.combat(id) then return end
    local own = Field.team(battle, side)
    if not own then return end
    offer(battle, own, id)
    local hero, h, target, row = own.hero, own.leader, e.target, book(id)
    local rank = math.max(0, hero:mastery(id))
    local base, factor = row:effect(rank), row.force
    local effect, strong = base, factor
    if A.oneOf(id, Book.renew) then renew(battle, side, id, rank, target) end
    if h.human then
        strong = Power.revivePower(h, id, strong)
        if id == spell.backlash and A.count(A.sets.Veil, h.worn) == 3 then change.mass:set(side, 1) end
        effect += Power.statBonus(h, id, strengthOf(own, kept.boosted:on(side)))
    end
    if not battle.quick then effect += Magic.specialtyEffect(h, id) end
    local week = game.magicWeek
    if week == weeks.haste and id == spell.tailWind and not force.hastened:on(side) then
        force.hastened:set(side, 1)
        pace(battle, side, 1)
    elseif week == weeks.slow and id == spell.muckAndMire and not force.slowed:on(side) then
        force.slowed:set(side, 1)
        pace(battle, Combat.enemy(side), -1)
    end
    if force.weekSchool:on(side) and not force.grand:on(side) and Magic.school(id) == force.weekSchool:get(side) and A.chance(25) then
        change.elemental:set(side, 1)
    end
    local health = if target then target.count * target.health else 0
    if id == spell.clone and Field.played(battle) and target and target.alive and health >= 2000 then
        local cost = math.min(health // 2000, math.max(0, hero.mana - 18))
        if cost > 0 then
            hero.mana -= cost
            ui:log(words.cloneCost({hero = hero.name, mana = cost}))
        end
    end
    if A.enabled(A.choice.spellTrainer) and h.human and Book.target(id, 0) ~= 0 then
        local key, lessons = Book.trainingTrack(id), Magic.potential(h)
        local upgrade = trained(hero, key)
        effect += Power.lessonEffect(id) * upgrade
        if force.lessons:get(side) < lessons.quota and Book.target(id, upgrade) ~= 0
            and (not battle.quick or A.chance(30)) and A.chance(lessons.probability) then
            change.lesson:set(side, 1)
            local progress = Careers.practice(key)
            progress:set(hero, math.min(2147483647, progress:get(hero) + 1))
        end
    end
    change.spell:set(side, id)
    change.effect:set(side, effect - base)
    change.force:set(side, strong - factor)
    kept.strength:set(side, if rank == C.mastery.expert then effect else row:effect(C.mastery.expert))
    kept.lifeBefore:set(side, if target then target.life else 0)
end

-- The spell table of the present spell.
local function present(e: E.SpellNumber): C.Side?
    local battle, id = game.battle, assert(e.spell).id
    if not battle or not e.hero or battle:hero(battle.control) ~= e.hero then return nil end
    return if change.spell:get(battle.control) == id then battle.control else nil
end
local function effect(e: E.SpellNumber, r: E.SpellNumberResult)
    local side = if e.ordered then present(e) else nil
    if side then r.value += change.effect:get(side) end
end
-- The training of the class counts for every spell that harms, and for what
-- the computer and the lines of help expect of it.
local function harm(e: E.SpellNumber, r: E.SpellNumberResult)
    local battle, hero, id = game.battle, e.hero, assert(e.spell).id
    if not battle or not hero or not Magic.hurts(id) then return end
    local own = Field.head(battle, if battle:hero(C.side.attacker) == hero then C.side.attacker else C.side.defender)
    if not own or own.hero ~= hero then return end
    local rank = math.min(C.mastery.expert, Magic.bestSchool(own.leader, id, Magic.ground(battle.ground)))
    if e.rank == rank then r.value += training(hero, own.leader, own.side, id, rank) end
end
local function strong(e: E.SpellNumber, r: E.SpellNumberResult)
    local side = present(e)
    if side then r.value += change.force:get(side) end
end
local function mass(e: E.SpellNumber, r: E.SpellNumberResult)
    local side = present(e)
    if side and change.mass:on(side) then r.value = C.flag.yes end
end

-- A specialist who casts once more has to stay with some spells.
local function allowed(e: E.SpellNumber, r: E.SpellNumberResult)
    local battle, id = game.battle, assert(e.spell).id
    if not battle or not e.hero or Spells.adventure(id) then return end
    for side = 0, 1 do
        if battle:hero(side) == e.hero and Field.closed[id]:on(side) then r.value = C.flag.no end
    end
end

-- Masters of Earth have their own pictures of two spells.
local pictures = {[spell.meteorShower] = "Meteor.def", [spell.decay] = "Implosion.def"}
local function picture(e: E.SpellPicture, r: E.SpellPictureResult)
    local file, own = pictures[e.spell], Field.team(e.battle, e.battle.control)
    if file and own and Field.current(e.battle) == "hero"
        and own.leader.career.skills[skill.schoolOfEarthMagic] >= C.mastery.master then r.sprite = file end
end

local function duration(h: Records.Adventurer): number
    local worn, skills = h.worn, h.career.skills
    local turns = h.primary[C.primary.power] + 13
    for _, one in ipairs(Gear.conjuring) do
        if worn[one.id] then turns += one.power end
    end
    if worn[C.item.ringOfTheMagi] then turns += 100 end
    for id = skill.schoolOfFireMagic, skill.schoolOfEarthMagic do
        if skills[id] >= C.mastery.expert then turns += 2 end
    end
    if skills[skill.sorcery] == C.mastery.grandmaster then turns += 10 end
    return G.measure("duration", turns, {low = 0, high = 1000})
end

-- The spells that stay on a stack for some rounds, by the Power of the hero.
-- Between them stand others that work at once, for the whole battle or until
-- the next blow.
local lasting = {
    spell.dispel, spell.cure, spell.resurrection, spell.animateDead, spell.sacrifice, spell.disruptiveRay, spell.frenzy,
    spell.titansLightningBolt, spell.berserk,
}
local function enchantment(id: C.Spell): boolean
    return id >= spell.shield and id <= spell.blind and not A.oneOf(id, lasting)
end
local function rounds(e: E.StackNumber, r: E.StackNumberResult)
    local hero = e.battle:hero(e.battle.control)
    if hero and A.enabled(A.choice.shortSpells)
        and enchantment(e.spell) then
        r.value = math.max(1, duration(Facts.leader(hero)))
    end
end

-- The enemy hero watches with Eagle Eye.
local function watch(battle: W.Battle, id: C.Spell)
    local own = Field.team(battle, Combat.enemy(battle.control))
    if not own or not Field.played(battle) then return end
    local hero, h = own.hero, own.leader
    local rank, pieces = h.career.skills[skill.eagleEye], A.count(A.sets.Eagle, h.worn)
    if (rank == 0 and pieces < 3) or not h.worn[C.item.spellbook] or Spells.adventure(id) or hero:knows(id)
        or h.career.skills[skill.wisdom] < book(id).level - 2 then return end
    local chance = Magic.skillAt(rank, 40, 55, 65, 75, 100)
    if h.worn[C.item.birdOfPerception] then chance += 15 end
    if h.worn[C.item.stoicWatchman] then chance += 20 end
    if h.worn[C.item.emblemOfCognizance] then chance += 25 end
    if not A.chance(chance) or not hero:teach(id) then return end
    Field.closed[id]:set(own.side, 0)
    if not h.human then return end
    if not battle.quick then ui:message(words.eagleEye({hero = hero.name, spell = book(id).name}), {C.picture.spell, id}) end
    if hero:primary(C.primary.power) < 99 then hero:improve(C.primary.power, if pieces == 3 and rank > 0 then 2 else 1) end
end

local function seen(e: E.SpellCast, _: E.SpellCastResult)
    if Field.current(e.battle) == "hero" and e.side == e.battle.control then watch(e.battle, e.spell) end
end

local function improve(battle: W.Battle, own: Team, id: C.Spell)
    local hero, h, side = own.hero, own.leader, own.side
    local lessons, key = Magic.potential(h), Book.trainingTrack(id)
    local rank = trained(hero, key)
    local goal = Book.target(key, rank)
    if change.lesson:on(side) and force.lessons:get(side) < lessons.quota and goal > 0 and Careers.practice(key):get(hero) >= goal then
        Careers.mastery(key):set(hero, rank + 1)
        force.lessons:set(side, force.lessons:get(side) + 1)
        ui:log(words.lessonReached({spell = book(id).name, lesson = rank + 1}))
        ui:sound("CLIMAX.wav")
    end

    local hit, struck = kept.hitSpell:get(side), battle:stack(kept.hitStack:get(side))
    if not Spells.strike(hit) or force.lessons:get(side) >= lessons.quota or not struck
        or not A.chance(lessons.probability) then return end
    -- Only Chain Lightning and the battlefield-wide spells can improve
    -- without killing the target.
    if struck.alive and hit ~= spell.chainLightning and not Spells.fieldWide(hit) then return end
    if hit == spell.decay and struck.tier <= 3 then return end
    if (hit == spell.fireblast or hit == spell.meteorShower) and struck.tier <= 1 then return end
    if hit == spell.chainLightning and (h.career.skills[skill.schoolOfAirMagic] == 0 or not A.chance(25)) then return end
    local progress, ring = Careers.practice(hit), h.worn[C.item.ringOfTheMagi]
    local over = progress:get(hero) - h.level - (if ring or h.worn[C.item.capeOfConjuring] then 5 else 0)
    if G.roll(0, 10) <= over then return end
    local bonus = progress:get(hero) + (if ring then 2 else 1)
    progress:set(hero, bonus)
    Careers.mastery(hit):set(hero, math.min(1000, bonus))
    force.lessons:set(side, force.lessons:get(side) + 1)
    ui:log(words.damageImproved({spell = book(hit).name, bonus = math.min(1000, bonus)}))
    ui:sound("CLIMAX.wav")
end

-- One recast per order. Later sources stay available when an earlier one
-- pays for this cast, and a specialty may restrict the next spell.
local function finish(e: E.Ordered, _: E.OrderedResult)
    local battle, side, id = e.battle, Field.commander:get(e.battle), e.spell
    if battle.placement or not Spells.combat(id) then return end
    local own = Field.team(battle, side)
    if not own then return end
    local h, hero, repeats = own.leader, own.hero, change.elemental:on(side)
    local spent = battle:spent(side)
    local function recast(message: string)
        spent = false
        battle:recast(side)
        force.casts:set(side, math.min(1000, force.casts:get(side) + 1))
        ui:log(message)
        ui:sound("FORTUNE.wav")
    end
    local function close(stays: (C.Spell) -> boolean)
        for _, other in ipairs(Field.combatSpells) do
            if not stays(other) then Field.closed[other]:set(side, 1) end
        end
    end
    local function less(field: State.Saved<C.Side, C.Amount>) field:set(side, field:get(side) - 1) end

    if spent and force.master:on(side) and not repeats then
        less(force.master)
        recast(words.masterCast())
    end
    if spent and force.grand:on(side) then
        less(force.grand)
        recast(words.grandmasterCast())
    end
    if spent and force.tomes:on(side) and not force.week:on(side) and not repeats and not force.master:on(side) then
        less(force.tomes)
        recast(words.tomeCast())
    end
    local arrow, wins = battle:stack(kept.arrow:get(side)), Careers.arrowWins:get(hero)
    if id == spell.magicBolt and h.human and not battle.quick and arrow and not arrow.alive
        and force.arrows:get(side) < 2 and wins <= 4 * h.level then
        force.arrows:set(side, force.arrows:get(side) + 1)
        Careers.arrowWins:set(hero, math.min(1000, wins + 1))
        ui:log(words.arrowImproved())
        ui:sound("CLIMAX.wav")
    end
    if id == spell.removeObstacle and h.human and not battle.quick
        and h.career.skills[skill.schoolOfFireMagic] >= C.mastery.master
        and spent and not force.grand:on(side) and A.chance(h.primary[C.primary.power] + 30) then
        recast(words.obstacleCast())
    end
    if spent and not battle.quick and not force.grand:on(side) and not force.week:on(side) and not repeats
        and not force.tomes:on(side) and not force.master:on(side) then
        if force.special:on(side) then
            less(force.special)
            recast(words.specialistCast())
        elseif force.expert:on(side) then
            less(force.expert)
            recast(words.spellSpecialtyCast())
            if winsCasts(h.spellSpecialty) and id ~= h.spellSpecialty then
                close(function(other) return other == h.spellSpecialty end)
            end
        elseif h.specialty == skill.sorcery and force.sorcery:get(side) <= Magic.thresholds(h.level, {20, 40, 50, 80, 100})
            and A.chance(h.level + 9) then
            force.sorcery:set(side, force.sorcery:get(side) + 1)
            recast(words.sorceryCast())
            close(function(other)
                return Magic.hurts(other) and other ~= spell.titansLightningBolt
            end)
        elseif Kinds.school(h.specialty)
            and force.schools:get(side) <= Magic.thresholds(h.level, {25, 40, 60, 80, 100}) and A.chance(h.level + 9) then
            force.schools:set(side, force.schools:get(side) + 1)
            recast(words.schoolCast())
            if Magic.schoolSkill(Magic.school(id)) ~= h.specialty then
                close(function(other) return Magic.schoolSkill(Magic.school(other)) == h.specialty end)
            end
        end
    end
    if spent and repeats and game.magicWeek >= weeks.repeatFire and game.magicWeek <= weeks.repeatAir then
        recast(words.weekCast())
    end
    if spent and force.week:on(side) and not force.grand:on(side) then
        less(force.week)
        recast(words.weekCast())
    end
    if A.enabled(A.choice.spellTrainer) and h.human then improve(battle, own, id) end
    change.spell:set(side, 0)
    kept.boosted:set(side, 0)
end

-- The health of all the elementals that a hero calls decides their number.
-- Only a Grandmaster casting at Expert rank calls upgraded ones in combat.
-- An officer calls them by its magic.
local function calls(e: E.SpellNumber): (Team?, boolean)
    local id, battle = assert(e.spell).id, game.battle
    if G.enabled("remagic") or not Spells.elemental(id) or not e.hero then return nil, false end
    if battle then
        local own = Field.team(battle, battle.control)
        return if own and own.hero == e.hero then own else nil, true
    end
    return {
        side = C.side.attacker, hero = e.hero, leader = Facts.leader(e.hero),
        officer = Facts.officer(e.hero) or Facts.nobody, power = e.power,
    }, false
end

local function summons(e: E.SpellNumber, r: E.SpellNumberResult)
    local own, fighting = calls(e)
    local id = assert(e.spell).id
    if own and fighting and e.ordered and e.rank == C.mastery.expert
        and own.leader.career.skills[Magic.schoolSkill(Magic.school(id))] == C.mastery.grandmaster then
        r.value = Book.greater[id - spell.summonFireElemental + 1]
    end
end

local function quantity(e: E.SpellNumber, r: E.SpellNumberResult)
    local own, fighting = calls(e)
    local id, unit, battle = assert(e.spell).id, game:creature(e.base), game.battle
    if not own or not unit then return end
    if not e.ordered then
        local active = if battle then battle.active else nil
        if not battle or not active or not Commanders.leads(active) then return end
        local mask = Magic.school(id)
        local count = (own.officer.magic + 1) * (if bit32.btest(Magic.ground(battle.ground), mask) then 3 else 2)
        r.value = if own.leader.worn[Magic.orb(mask)] then A.percent(count, 125) else count
        return
    end
    local strength = strengthOf(own, fighting and kept.boosted:on(own.side))
    local upgrade = if A.enabled(A.choice.spellTrainer) then trained(own.hero, Book.trainingTrack(id)) else 0
    r.value = 1 + (Power.spiritHealth(own.leader, id, strength, upgrade) - 1) // math.max(1, unit.health)
end

-- A Druid keeps up to three stacks' enchantments for the next battle. Each
-- of the eight places has the creature plus one and two words of ten ranks
-- of three bits, zero for none. Record 0 has a bit for each place that was
-- drawn, from bit 4 on.
local carried = table.freeze({
    spell.shield, spell.airShield, spell.fireShield, spell.protectionFromAir, spell.protectionFromFire,
    spell.protectionFromWater, spell.protectionFromEarth, spell.antiMagic, spell.backlash, spell.bless,
    spell.bloodLust, spell.precision, spell.toughSkin, spell.prayer, spell.mirth, spell.fortune, spell.tailWind,
    spell.slayer, spell.frenzy, spell.counterstroke
})
local record: {State.Saved<W.Hero, C.Amount>} = {}
for i = 0, 48 do record[i] = Careers.one("druid." .. tostring(i)) end

local function remember(e: E.BattleEnded, _: E.BattleEndedResult)
    local battle = e.battle
    if not Field.played(battle) then return end
    for side = 0, 1 do
        local hero = battle:hero(side)
        if not hero or hero.guest or not hero.owner or A.follow(hero).path ~= A.path.druid then continue end
        local previous, places = -1, 0
        for _ = 1, 3 do
            local place = G.roll(0, 7)
            if place == previous then place = G.roll(0, 7) end
            previous = place
            places = bit32.bor(places, bit32.lshift(1, place))
        end
        -- An empty draw still replaces what the place held before.
        for i = 0, 48 do
            if record[i]:on(hero) then record[i]:set(hero, 0) end
        end
        for i, stack in ipairs(battle:stacks(side)) do
            if i > 8 then break end
            if not bit32.btest(places, bit32.lshift(1, i - 1)) or not stack.alive then continue end
            local bits = {0, 0}
            for n, id in ipairs(carried) do
                local left = stack:effect(id)
                if left > 0 and left <= 99 then
                    local word = 1 + (n - 1) // 10
                    bits[word] = bit32.bor(bits[word], bit32.lshift(1 + stack:effectRank(id), (n - 1) % 10 * 3))
                end
            end
            local first = 1 + (i - 1) * 3
            record[first]:set(hero, stack.creature + 1)
            record[first + 1]:set(hero, bits[1])
            record[first + 2]:set(hero, bits[2])
        end
        record[0]:set(hero, bit32.bor(bit32.lshift(places, 4), 1))
    end
end

local function recall(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle = e.battle
    if battle.round ~= 1 then return end
    for side = 0, 1 do
        local hero = battle:hero(side)
        if not hero or not record[0]:on(hero) then continue end
        local places = bit32.rshift(record[0]:get(hero), 4)
        record[0]:set(hero, 0)
        for i, stack in ipairs(battle:stacks(side)) do
            if i > 8 then break end
            local first = 1 + (i - 1) * 3
            if not stack.alive or not bit32.btest(places, bit32.lshift(1, i - 1)) or record[first]:get(hero) ~= stack.creature + 1 then
                continue
            end
            for n, id in ipairs(carried) do
                local word = record[first + 1 + (n - 1) // 10]:get(hero)
                local rank = bit32.band(bit32.rshift(word, (n - 1) % 10 * 3), 7)
                if rank < 1 or rank > 4 then continue end
                -- Leaving tactics still has one round reset ahead of it.
                stack:affect(id, if battle.arranged then 3 else 2, rank - 1)
                ui:sound("PRAYER.wav")
            end
        end
    end
end

return table.freeze({
    force = force, training = training, harm = harm, restart = restart,
    setup = setup, lend = lend, round = round, open = open, begin = begin, effect = effect, strong = strong,
    mass = mass, allowed = allowed, picture = picture, rounds = rounds, seen = seen, finish = finish, summons = summons,
    quantity = quantity, remember = remember, recall = recall,
})
