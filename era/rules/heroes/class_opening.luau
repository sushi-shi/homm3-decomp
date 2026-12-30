--!strict
-- What the heroes, the officers and the war machines of the advanced classes
-- do before and in the first two rounds of a battle.
--
--     BattleSetup    the training of both heroes, then their gifts to the army
--     BattleStarted  the pace of the troops after the tactics phase
--     round 1        sieges, the volley of an own Ballista, the officers' auras
--     first turn     the ray of an Eagle Eye
--     round 2        the opening pace is over
local C = require("../api/catalog")
local Combat = require("../api/combat")
local E = require("../api/events")
local G = require("../api/game")
local Hex = require("../api/hex")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local Roles = require("./career_officer_roles")
local A = require("./class_traits")
local Commanders = require("./commanders")
local Facts = require("./class_facts")
local Field = require("./class_field")
local M = require("./class_machines")
local Magic = require("./class_magic")
local Records = require("./class_records")
local text, trait, kept = T.advanced_classes.battle, C.trait, Field.kept
local grade, upgrade = Records.grade, Records.upgrade
local game, ui = W.game, W.ui
local sets, percent = A.sets, A.percent
type Team = Field.Team

type Numbers = {
    attack: number, defense: number, health: number, low: number, high: number, speed: number, casts: number,
}
local function numbers(stack: W.Stack): Numbers
    return {
        attack = stack.attack, defense = stack.defense, health = stack.health, low = stack.minDamage,
        high = stack.maxDamage, speed = stack.speed, casts = stack.casts,
    }
end

-- Give a stack the numbers that have changed.
local function outfit(stack: W.Stack, n: Numbers)
    local old = numbers(stack)
    if n.attack ~= old.attack then stack.attack = math.max(0, n.attack) end
    if n.defense ~= old.defense then stack.defense = math.max(0, n.defense) end
    if n.health ~= old.health then stack.health = math.max(1, n.health) end
    if n.high ~= old.high then stack.maxDamage = math.max(0, n.high) end
    if n.low ~= old.low then stack.minDamage = math.max(0, n.low) end
    if n.speed ~= old.speed then stack.speed = math.max(0, n.speed) end
    if n.casts ~= old.casts then stack.casts = math.max(0, n.casts) end
end

local function troop(stack: W.Stack): boolean
    return not C.creatures.siege(stack.creature)
end

local function hybrid(own: Team, path: A.Path): boolean
    local career = own.leader.career
    return career.path == path and career.level >= C.mastery.master
end

type Scope = "machines" | "army" | "troops"
-- The army includes towers. Troops exclude all siege units.
local function enchant(battle: W.Battle, side: C.Side, scope: Scope, spell: C.Spell, rounds: number, rank: C.Mastery)
    for _, stack in ipairs(battle:stacks(side)) do
        local reached = if scope == "troops" then troop(stack)
            elseif scope == "machines" then C.creatures.machine(stack.creature) else not C.creatures.machine(stack.creature)
        if stack.alive and reached then stack:affect(spell, rounds, rank) end
    end
end

local function amplify(n: Numbers, rate: number)
    n.attack = percent(n.attack, rate)
    n.defense = percent(n.defense, rate)
    n.health = percent(n.health, rate)
    n.low = percent(n.low, rate)
    n.high = percent(n.high, rate)
    n.speed = percent(n.speed, rate)
end

-- What the hero has prepared, worked out once for the whole battle.
local function train(own: Team)
    local side, hero, h = own.side, own.hero, own.leader
    local w, item, skills = h.worn, C.item, h.career.skills
    local plan = M.output(h, Facts.plan(hero))
    kept.shots:set(side, plan.shots)
    kept.efficiency:set(side, plan.efficiency)
    if skills[C.skill.battlefieldBallistics] > 0 and w[item.ballista] and not G.enabled("opening_artillery") then
        local shots = Magic.volley(h, plan.efficiency, hero.specialty, hero.specialtySubject)
        kept.volleyMin:set(side, math.min(1000000, shots.low))
        kept.volleyMax:set(side, math.min(1000000, shots.high))
    end
    if skills[C.skill.eagleEye] > 0 then
        local magic = Magic.ray(h)
        kept.boltBase:set(side, magic.base)
        kept.boltTimes:set(side, magic.multiplier)
    end
    kept.omen:set(side, A.omen(h))
    if Magic.grandmage(h) and G.roll(0, 10) <= 3 + (if w[item.charmOfMana] then 1 else 0)
        + (if w[item.talismanOfMana] then 2 else 0) + (if w[item.wizardsWell] then 3 else 0) then
        local id = G.roll(C.spell.magicBolt, C.spell.meteorShower)
        if hero:knows(id) then
            local tools = (if w[item.mysticOrbOfMana] then 1 else 0) + (if w[item.wizardsWell] then 1 else 0)
            kept.foreseen:set(side, id)
            kept.foresight:set(side, G.roll(10, 100) + 40 * tools)
        end
    end
end

local function slowBy(foe: Team?): number
    if not foe then return 0 end
    local worn, loss = foe.leader.worn, 0
    if worn[C.item.blankHornedRing] then loss += 1 end
    if worn[C.item.blankBoots] then loss += 1 end
    if worn[C.item.blankSurcoat] then loss += 1 end
    return loss
end

local function slowed(n: Numbers, loss: number)
    n.speed -= math.clamp(n.speed - 3, 0, loss)
end

-- What the hero's equipment and skills give to the army that stands ready.
local function equip(battle: W.Battle, own: Team, foe: Team?)
    local side, h, o, hero = own.side, own.leader, own.officer, own.hero
    local w, s, played = h.worn, h.career.skills, Field.played(battle)
    local scouting: Field.Report, bonus = 0, 0
    if played and w[C.item.speculum] and w[C.item.spyglass] and s[C.skill.scouting] > 0 then
        scouting = G.roll(Field.report.attack, Field.report.speed)
        bonus = if scouting == Field.report.health then G.roll(3, 7) + h.level // 7
            elseif scouting == Field.report.speed then G.roll(1, 2) + h.level // 20 else G.roll(1, 4) + h.level // 10
        kept.scouted:set(side, scouting)
        kept.scoutBonus:set(side, bonus)
    end
    local aid = 100 + 2 * s[C.skill.firstAid]
    if h.specialty == C.skill.firstAid then aid += (h.level + 10) // 15 + 1 end
    local power = if A.count(sets.Soldier, w) >= 2 then 105 else 100
    if bit32.btest(h.career.path, A.path.warrior) and h.career.level >= C.mastery.master then
        power += if h.career.path ~= A.path.warrior then 10
            elseif h.career.level == C.mastery.grandmaster then 20 else 15
    end
    local angels = if played then A.count(sets.Angels, w) else 0
    local slow, life = slowBy(foe), 100
    if w[C.item.ringOfVitality] then life += 2 end
    if w[C.item.ringOfLife] then life += 4 end
    if w[C.item.vialOfLifeblood] then life += 6 end
    local gunner = hero.specialty == C.specialty.creature and hero.specialtySubject == C.creature.ballista
    for _, stack in ipairs(battle:stacks(side)) do
        local t, alive, troops = numbers(stack), stack.alive, troop(stack)
        local living, undead, tier = stack:is(trait.alive), stack:is(trait.undead), stack.tier
        if troops and alive then
            if scouting == Field.report.attack then t.attack += bonus
            elseif scouting == Field.report.defense then t.defense += bonus
            elseif scouting == Field.report.health then t.health += math.max(1, percent(t.health, bonus))
            elseif scouting == Field.report.speed then t.speed += bonus end
            if s[C.skill.firstAid] > 0 then t.health = math.max(t.health + 1, percent(t.health, aid)) end
        end
        if t.high > 0 and power > 100 then t.high = math.max(t.high + 1, percent(t.high, power)) end
        if gunner and alive and stack.creature == C.creature.ballista then
            t.low += h.level // 8
            t.high += h.level // 8
        end
        if alive and Commanders.leads(stack) and A.passive(o, Records.passive.attackAndDefense) then
            local rate = percent(25, o.traits[Records.trait.passive])
            t.attack += percent(h.primary[C.primary.attack], rate)
                - (if o.faction == C.faction.fortress then h.primary[C.primary.attack] // 2 else 0)
            t.defense += percent(h.primary[C.primary.defense], rate)
                - (if o.faction == C.faction.fortress then h.primary[C.primary.defense] // 2 else 0)
        end
        if troops then
            if angels >= 5 and alive then
                t.health = percent(t.health, if angels == 5 then 105 else 120)
                t.speed += angels - 4
            end
            slowed(t, slow)
            if w[C.item.blankSword] and alive then t.high += 1 end
            if w[C.item.blankArmor] then t.health = percent(t.health, 110) end
            if w[C.item.pendantOfLife] and living then t.health += 2 end
            if w[C.item.pendantOfDeath] and undead then
                t.attack += 1
                t.defense += 1
                t.speed += 1
            end
            if w[C.item.shieldOfTheDwarvenLords] and tier <= 2 then t.health += tier end
            if life > 100 and living then t.health = percent(t.health, life) end
        end
        outfit(stack, t)
    end
end

local function prepare(e: E.BattleSetup, _: E.BattleSetupResult)
    local battle = e.battle
    local teams: {[C.Side]: Team?} = {[0] = Field.team(battle, C.side.attacker), Field.team(battle, C.side.defender)}
    for side = 0, 1 do
        local own = teams[side]
        if own then train(own) end
    end
    for side = 0, 1 do
        local own, foe = teams[side], teams[Combat.enemy(side)]
        if own then
            equip(battle, own, foe)
        elseif foe then
            for _, stack in ipairs(battle:stacks(side)) do
                if not troop(stack) then continue end
                local t = numbers(stack)
                slowed(t, slowBy(foe))
                outfit(stack, t)
            end
        end
    end
    -- Deployment can add casters after the initial bonuses.
    for side = 0, 1 do
        local hero = battle:hero(side)
        if not hero or not hero:wears(C.item.slavasRingOfPower) then continue end
        for _, stack in ipairs(battle:stacks(side)) do
            if stack.casts > 0 then stack.casts += 1 end
        end
    end
end

local function commander(own: Team, stack: W.Stack, t: Numbers)
    local h, o = own.leader, own.officer
    local v = o.traits
    if t.casts > 0 then t.casts -= 1 end
    if A.enabled(A.choice.weakOfficers) then
        t.attack -= h.primary[C.primary.attack] - h.primary[C.primary.attack] // 4
        t.defense -= h.primary[C.primary.defense] - h.primary[C.primary.defense] // 4
    end
    t.attack = percent(t.attack, v[Records.trait.attack])
    t.defense = percent(t.defense, v[Records.trait.defense])
    t.speed = math.max(1, percent(t.speed, v[Records.trait.speed]) + o.constant)
    t.low = percent(t.low, v[Records.trait.damage])
    t.high = percent(t.high, v[Records.trait.damage])
    t.health = math.max(1, percent(t.health, v[Records.trait.health]))
    if A.officerShoots(o.path) then
        stack:mark(trait.shootingArmy, true)
        stack.shots = 24
    end
    if A.oneOf(o.path, {Records.role.caster, Records.role.archMage, Records.role.warden}) then t.casts += 1 end
    if Roles.undeadTroops(o.path) then
        stack:mark(trait.undead, true)
        stack:mark(trait.noMorale, true)
    end
    if o.path == Records.role.fireMage then
        stack:mark(trait.multiHeaded, false)
        stack:mark(trait.shootingArmy, false)
        stack.shots = 0
    end
    if o.path == Records.role.king and o.master then stack:mark(trait.noMorale, true) end
end

-- The speed of the first round, taken back in the second.
type Pace = {read pace: number, read supply: number, read hunter: boolean}
local function opening(own: Team, second: boolean): Pace
    local h = own.leader
    local s, pace = h.career.skills, 0
    if s[C.skill.pathfinding] > 0 then pace = if h.specialty == C.skill.pathfinding then h.level // 15 + 2 else 1 end
    if s[C.skill.logistics] == C.mastery.master or (not second and s[C.skill.logistics] == C.mastery.grandmaster) then
        pace += 1
    end
    local supply = if h.worn[C.item.ammoCart]
        then M.gradeValue(Facts.plan(own.hero).levels[upgrade.supplyCart], 1, 1, 2) else 0
    return {pace = pace, supply = supply, hunter = hybrid(own, A.path.hunter)}
end

local function guest(stack: W.Stack): boolean
    return stack:is(trait.summoned)
end

local function deploy(battle: W.Battle, own: Team)
    local side, h = own.side, own.leader
    local fast, rank = opening(own, false), h.career.skills[C.skill.battleTactics]
    local skill, speed = A.rankValue(C.skill.battleTactics, rank), Magic.skillAt(rank, 0, 1, 1, 2, 2)
    local damage = if rank == C.mastery.grandmaster then 1 else 0
    if rank > 0 and (h.hero == C.hero.gerwulf or h.hero == C.hero.lacus) then
        skill += h.level // 7
        if h.level >= 10 then damage += 1 end
        if h.level >= 20 then speed += 1 end
    end
    for i, stack in ipairs(battle:stacks(side)) do
        if not troop(stack) then continue end
        local t, mobile = numbers(stack), stack.alive and not guest(stack)
        if mobile then t.speed += fast.pace end
        if rank > 0 and stack.alive then
            t.speed += speed
            t.attack += skill
            t.defense += skill
            t.high += damage
        end
        if i <= 11 and h.career.path == A.path.warrior and h.career.level == C.mastery.grandmaster
            and (Magic.officer(stack.creature) or stack.hex == 20 + 10 * side) then
            amplify(t, 120)
        end
        if fast.hunter and not guest(stack) and not Magic.officer(stack.creature) and stack:is(trait.shootingArmy) then
            t.speed += 50
        end
        if stack.alive and Commanders.leads(stack) then commander(own, stack, t) end
        if mobile then t.speed += fast.supply end
        outfit(stack, t)
    end
    -- The mirror lasts for the first round. A round ends with the tactics phase.
    if h.worn[C.item.bucklerOfTheGnollKing] then
        enchant(battle, side, "troops", C.spell.backlash, if battle.arranged then 2 else 1, C.mastery.expert)
    end
end

local function start(e: E.BattleStarted, _: E.BattleStartedResult)
    for side = 0, 1 do
        local own = Field.team(e.battle, side)
        if own then deploy(e.battle, own) end
    end
end

-- Round two removes only the opening speed bonuses. The Hunter's first-shot
-- bonus is removed after pace and before the cart bonus.
local function slowDown(battle: W.Battle, own: Team)
    local fast = opening(own, true)
    for _, stack in ipairs(battle:stacks(own.side)) do
        if not troop(stack) then continue end
        local t, mobile = numbers(stack), stack.alive and not guest(stack)
        if mobile then t.speed -= fast.pace end
        if fast.hunter and not guest(stack) and not Magic.officer(stack.creature) and stack:is(trait.shootingArmy) and t.speed > 50 then
            t.speed -= 50
        end
        if mobile then t.speed -= fast.supply end
        t.speed = math.max(1, t.speed)
        outfit(stack, t)
    end
end

local function siege(battle: W.Battle, own: Team)
    local rank = own.leader.career.skills[C.skill.siegeBallistics]
    if rank == 0 then return end
    for _, stack in ipairs(battle:stacks(own.side)) do
        local t = numbers(stack)
        if C.creatures.machine(stack.creature) and stack.alive then
            t.health = percent(t.health, 100 + A.rankValue(C.skill.siegeBallistics, rank))
        end
        if battle.fort > 0 then t.attack += Magic.skillAt(rank, 2, 3, 4, 6, 8) end
        if stack:is(trait.shootingArmy) then t.high += Magic.skillAt(rank, 1, 1, 2, 2, 3) end
        outfit(stack, t)
    end
end

-- Each living enemy stack gets one ticket, except for siege units and the
-- unused elemental slot. The whole volley shares the first target.
local function victim(battle: W.Battle, side: C.Side): W.Stack?
    local tickets: {W.Stack} = {}
    for _, stack in ipairs(battle:stacks(Combat.enemy(side))) do
        if stack.alive and stack.creature ~= C.creature.notUsed3 and troop(stack) then table.insert(tickets, stack) end
    end
    return if #tickets > 0 then tickets[G.roll(1, #tickets)] else nil
end

-- The volley kills for good: what falls to it cannot rise in this battle and
-- counts among the losses afterwards.
local lost = State.stack("classes.volleyLosses")
local function volley(battle: W.Battle, side: C.Side)
    local least, most = kept.volleyMin:get(side), kept.volleyMax:get(side)
    local hero, rival = battle:hero(side), battle:hero(Combat.enemy(side))
    if not hero or most == 0 or least > most or (rival and rival:wears(C.item.emblemOfCognizance)) then return end
    for _, ballista in ipairs(battle:stacks(side)) do
        if ballista.creature ~= C.creature.ballista or not ballista.alive then continue end
        local target = victim(battle, side)
        if not target then return end
        local before = target.count
        kept.opening:set(side, 1)
        for _ = 1, if hero:wears(C.item.miredInNeutrality) then 2 else 1 do
            if not ballista.alive or not target.alive then break end
            ballista:bombard(target, G.roll(least, most))
        end
        kept.opening:set(side, 0)
        local fallen = before - target.count
        if fallen > 0 and target.alive then
            target.initial = math.max(1, target.initial - fallen)
            lost:set(target, fallen)
        end
        return
    end
end

-- The ray comes with the first turn of the battle.
local function ray(e: E.StackTurn, _: E.StackTurnResult)
    local battle = e.battle
    for side = 0, 1 do
        if kept.rayed:on(side) then continue end
        kept.rayed:set(side, 1)
        local own = Field.team(battle, side)
        if not own or kept.boltTimes:get(side) == 0 then continue end
        local rival = battle:hero(Combat.enemy(side))
        if rival and rival:wears(C.item.emblemOfCognizance) then
            ui:log(text.blockArtillery({hero = rival.name}))
            continue
        end
        -- Eagle Eye rolls its power even when no eligible target remains.
        local roll = G.roll(0, 49)
        local target = victim(battle, side)
        if not target then continue end
        local damage = A.amount((roll + kept.boltBase:get(side)) * kept.boltTimes:get(side) * kept.efficiency:get(side) // 100,
            math.max(0, target.life - 1))
        ui:sound("mag_ray.wav")
        if damage > 0 then target:lose(damage, C.effect.lightningDust) end
        ui:log(text.magicArtillery({hero = own.hero.name, damage = damage}))
    end
end

local taughtHealth = {1, 1, 2, 3, 4, 5, 7}
local taughtDamage = {1, 1, 1, 2, 2, 2, 3}
local function treatment(hero: W.Hero, stack: W.Stack, t: Numbers)
    local function got(stat: Field.Treatment): number
        return math.clamp(Field.treated(stack.creature, stat):get(hero), 0, 1000)
    end
    t.attack += got(Field.treatment.attack)
    t.defense += got(Field.treatment.defense)
    t.speed += got(Field.treatment.speed)
    if stack.tier >= 1 and stack.tier <= 7 then
        t.health += got(Field.treatment.health) * taughtHealth[stack.tier]
        local bonus = got(Field.treatment.damage) * taughtDamage[stack.tier]
        t.low += bonus
        t.high += bonus
    end
end

local function firstRound(battle: W.Battle, side: C.Side, own: Team?, foe: Team?)
    local enemy, played = Combat.enemy(side), Field.played(battle)
    local chief, rival = Commanders.stack(battle, side), Commanders.stack(battle, enemy)
    local commanded = own ~= nil and chief ~= nil and chief.alive
    local o = if own then own.officer else Facts.nobody
    local levels: Records.Levels? = if own then Facts.plan(own.hero).levels else nil
    local warcry = foe ~= nil and hybrid(foe, A.path.battlemage)
    local peace = foe ~= nil and rival ~= nil and rival.alive and A.passive(foe.officer, Records.passive.weakenEnemies)
    local rate = if foe
        then math.clamp(99 - foe.officer.level // 5 - foe.officer.traits[Records.trait.passive] // 20, 1, 100) else 100
    local worn = if own then own.leader.worn else nil
    local function complete(set: typeof(sets.Battle)): boolean
        return worn ~= nil and played and A.count(set, worn) == #set.items
    end
    local armed = complete(sets.Battle)
    local total, tent = 1, false
    local slowest: W.Stack? = nil
    for i, stack in ipairs(battle:stacks(side)) do
        local t, alive, unit, troops = numbers(stack), stack.alive, stack.creature, troop(stack)
        if unit == C.creature.firstAidTent then tent = true end
        -- The Catapult counts with the troops, the other machines and the towers do not.
        if alive and (not C.creatures.siege(unit) or unit == C.creature.catapult) then total += stack.count * t.health end
        if own and levels and alive then
            if unit == C.creature.ballista then
                t.health += A.rankValue(C.skill.battlefieldBallistics,
                    own.leader.career.skills[C.skill.battlefieldBallistics])
            end
            if levels[upgrade.treatment] == grade.ultimate then treatment(own.hero, stack, t) end
        end
        if troops and alive and warcry then t.health = math.max(1, percent(t.health, 90)) end
        if commanded and i <= 11 and alive then
            if (unit == C.creature.firstAidTent and A.passive(o, Records.passive.tentHealing))
                or (unit == C.creature.ballista and A.passive(o, Records.passive.ballista)) then
                t.health += percent(o.level * 15, o.traits[Records.trait.passive])
            end
            if unit == C.creature.ballista and A.passive(o, Records.passive.ballista) then
                local bonus = percent(o.level // 9 + 1, o.traits[Records.trait.passive])
                t.low += bonus
                t.high += bonus
            end
        end
        if troops and alive and peace then
            if t.health > 3 then t.health = math.max(1, percent(t.health, rate)) end
            if t.low > 2 then t.low = math.max(1, percent(t.low, rate)) end
            if t.high > 3 then t.high = math.max(t.low, percent(t.high, rate)) end
        end
        if commanded and battle:human(C.side.defender) and o.faction == C.faction.conflux and o.magic > 0
            and Commanders.leads(stack) then
            t.casts = math.max(0, t.casts - o.magic + 1)
        end
        if (not own or not battle:human(side)) and Magic.officer(unit) then t.casts = 0 end
        if troops then
            if armed and alive then t.health += 5 end
            if worn and worn[C.item.pendantOfDispassion] then
                t.low += 1
                t.high += 1
            end
        end
        outfit(stack, t)
        if troops and i <= 11 and alive and t.speed > 1 and (not slowest or t.speed < slowest.speed) then slowest = stack end
    end
    if foe and warcry then ui:log(text.warCry({hero = foe.hero.name})) end
    if peace then ui:log(text.astralSpirit({reduction = 100 - rate})) end
    if not own or not levels then return end
    if tent then
        local h = own.leader
        local budget = total // 50 + Magic.skillAt(h.career.skills[C.skill.firstAid], 100, 250, 400, 600, 1000)
        if levels[upgrade.healCapacity] > 0 then
            budget = (budget + M.gradeValue(levels[upgrade.healCapacity], 300, 600, 1000))
                * M.gradeValue(levels[upgrade.healCapacity], 110, 115, 125) // 100
        end
        local helper = Field.nurse(battle, side)
        if helper and A.passive(helper, Records.passive.tentHealing) then
            budget += percent(helper.level * 30, helper.traits[Records.trait.passive])
        end
        M.supply(own.hero, side, A.amount(budget))
    else
        M.supply(own.hero, side, 0)
    end
    if hybrid(own, A.path.hunter) then ui:log(text.firstShot({hero = own.hero.name})) end
    if complete(sets.Light) then enchant(battle, side, "troops", C.spell.bless, 50, C.mastery.basic) end
    if complete(sets.Basilisk) then
        enchant(battle, enemy, "troops", C.spell.poison, 2, C.mastery.basic)
        ui:sound("POISON.wav")
    end
    if complete(sets.Dark) then enchant(battle, enemy, "troops", C.spell.curse, 50, C.mastery.basic) end
    if complete(sets.Veil) then
        enchant(battle, side, "troops", G.roll(C.spell.protectionFromAir, C.spell.protectionFromEarth), 50,
            C.mastery.basic)
    end
    if complete(sets.Pegasus) and slowest then slowest.speed += 5 end
end

-- Where the machines of a side stand: the hex that must hold the machine and
-- the hex whose six neighbors its aura reaches.
--        #  #
--      # [o] #
--        #  #
type Post = typeof({0 :: C.Hex, 0 :: C.Hex, C.creature.ballista :: C.Creature})
local posts: {[C.Side]: {Post}} = {
    [C.side.attacker] = {
        {18, 18, C.creature.ammoCart}, {51, 52, C.creature.ballista}, {153, 154, C.creature.firstAidTent}
    },
    [C.side.defender] = {
        {32, 32, C.creature.ammoCart}, {67, 67, C.creature.ballista}, {169, 169, C.creature.firstAidTent}
    },
}
local wards = {C.spell.shield, C.spell.airShield, C.spell.fireShield}
local function machineBuffs(battle: W.Battle, own: Team)
    local side, h, plan = own.side, own.leader, Facts.plan(own.hero)
    local levels, rate = plan.levels, M.output(h, plan).efficiency
    for i, stack in ipairs(battle:stacks(side)) do
        local t, engine = numbers(stack), C.creatures.machine(stack.creature)
        if engine then t.health = percent(t.health, rate) end
        if h.worn[C.item.crestOfValor] and i <= 11 and stack.hex == 20 + 10 * side then amplify(t, 115) end
        if levels[upgrade.fortification] > 0 and engine then
            t.defense += M.gradeValue(levels[upgrade.fortification], 5, 10, 20)
            t.health += M.gradeValue(levels[upgrade.fortification], 250, 500, 1000)
        end
        if h.worn[C.item.ammoCart] and levels[upgrade.enhancedArrows] > 0
            and (stack.creature == C.creature.ballista or troop(stack)) then
            if levels[upgrade.enhancedArrows] == grade.ultimate then t.low += 3 end
            t.high += levels[upgrade.enhancedArrows]
        end
        if h.worn[C.item.firstAidTent] and levels[upgrade.lifeAura] > 0 and stack:is(trait.alive) then
            t.health = math.max(t.health + 1, percent(t.health, 100 + 5 * levels[upgrade.lifeAura]))
        end
        outfit(stack, t)
    end
    local shields = levels[upgrade.shieldEnchantment]
    if shields > 0 then
        local pick = if shields == grade.ultimate then 0 else G.roll(1, 3)
        for i, spell in ipairs(wards) do
            -- 33% for Fire Shield and two thirds of the damage for the others.
            local strength = if spell == C.spell.fireShield then 33 else 66
            for _, stack in ipairs(battle:stacks(side)) do
                local engine = C.creatures.machine(stack.creature)
                local rounds = if engine
                        and (shields == grade.ultimate or (shields == grade.first) == (i == pick)) then 99
                    elseif not engine and shields == grade.ultimate then 1 else 0
                if rounds > 0 and stack.alive then stack:imbue(spell, rounds, C.mastery.expert, strength) end
            end
        end
    end
    if levels[upgrade.resistanceAura] ~= grade.ultimate then return end
    -- Even the same stack can receive the aura more than once.
    for _, post in ipairs(posts[side]) do
        local source = battle:at(post[1])
        if not source or source.creature ~= post[3] then continue end
        for _, hex in ipairs(Hex.neighbors(post[2])) do
            local stack = battle:at(hex)
            if not stack then continue end
            stack.attack += rate // 25
            stack.defense += rate // 25
            stack:show(C.effect.mirth)
        end
    end
end

-- The windows about the hero's scouts and visions, once the field shows.
local scoutingMessages = {text.scoutAttack, text.scoutDefense, text.scoutHealth, text.scoutSpeed}
local function announce(battle: W.Battle)
    if battle.quick then return end
    for side = 0, 1 do
        local hero, id = battle:hero(side), kept.foreseen:get(side)
        local spell = if id > 0 then game:spell(id) else nil -- bare number: 0 is no vision
        if hero and spell and hero.owner and hero.owner.human then
            ui:message(T.advanced_classes.magic.vision({
                hero = hero.name, spell = spell.name, bonus = kept.foresight:get(side),
            }), {C.picture.spell, id})
        end
    end
    for side = 0, 1 do
        local hero, scouting = battle:hero(side), kept.scouted:get(side)
        if hero and scouting > 0 then
            ui:message(scoutingMessages[scouting]({hero = hero.name, bonus = kept.scoutBonus:get(side)}))
        end
    end
end

local function each(battle: W.Battle, act: (W.Battle, Team) -> ())
    for side = 0, 1 do
        local own = Field.team(battle, side)
        if own then act(battle, own) end
    end
end

-- The opening of round one has two halves. The enchantments that a Druid
-- remembers come between them.
local function besiege(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle = e.battle
    if battle.round == 2 then
        each(battle, slowDown)
    elseif battle.round == 1 then
        announce(battle)
        each(battle, siege)
        for side = 0, 1 do volley(battle, side) end
    end
end

local function assemble(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle = e.battle
    if battle.round ~= 1 then return end
    local teams: {[C.Side]: Team?} = {[0] = Field.team(battle, C.side.attacker), Field.team(battle, C.side.defender)}
    for side = 0, 1 do firstRound(battle, side, teams[side], teams[Combat.enemy(side)]) end
end

local function strengthen(e: E.RoundStarted, _: E.RoundStartedResult)
    if e.battle.round == 1 then each(e.battle, machineBuffs) end
end

-- The creatures that the volley has killed are lost like the others.
local function count(e: E.BattleEnded, _: E.BattleEndedResult)
    for side = 0, 1 do
        for _, stack in ipairs(e.battle:stacks(side)) do
            if lost:on(stack) then stack.initial += lost:get(stack) end
        end
    end
end

local function luck(e: E.StackNumber, r: E.StackNumberResult)
    r.value -= kept.omen:get(Combat.enemy(e.stack.side))
end

return table.freeze({
    prepare = prepare, start = start, besiege = besiege, assemble = assemble, strengthen = strengthen, ray = ray,
    count = count, luck = luck,
})
