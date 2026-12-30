--!strict
-- The Commander on the field. It stands beside the army of its hero and
-- fights with the numbers of its sheet.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local Hex = require("../api/hex")
local State = require("../api/state")
local W = require("../api/world")
local Machines = require("../battle/machine_profiles")
local Commanders = require("./commanders")
local Roster = require("./companion_roster")
local Numbers = require("./commander_numbers")
local Officers = require("./career_officers")
local Service = require("./commander_service")
local game, ui = W.game, W.ui

type Commander = Commanders.Commander
local class, line, talent = Commanders.class, Commanders.line, Commanders.talent
local trait, spell = C.trait, C.spell

-- What a stack has from its talents beside the traits that the game knows.
local pierce = State.stack("commander.pierce")
local paralyze = State.stack("commander.paralyze")
local stare = State.stack("commander.stare")       -- the level that looks, from 1
local poison = State.stack("commander.poison")
local absorb = State.stack("commander.absorb")
local counters = State.stack("commander.counters")
local ward = State.stack("commander.ward")         -- the spell, if there is one
local shield = State.stack("commander.shield")     -- the chance to turn a blow aside
local regenerates = State.stack("commander.regenerates")
local second = State.stack("commander.second")     -- the spell after its own, plus 1
-- The hero's spell points when a Temple Guardian last looked.
local mana = State.side("commander.mana")

-- Give a stack the powers of a Commander. Its numbers come before.
local function empower(stack: W.Stack, n: Numbers.Numbers, level: number)
    stack:mark(trait.unique, true)
    stack:mark(trait.shootingArmy, n.ranged)
    stack:mark(trait.noMeleePenalty, n.ranged)
    stack:mark(trait.flyingArmy, n.flight)
    stack:mark(trait.freeAttack, n.freeAttack)
    stack:mark(trait.multiHeaded, n.adjacent)
    stack:mark(trait.hasExtendedAttack, n.breath)
    stack:mark(trait.dragon, n.breath)
    stack:mark(trait.twoAttacks, n.twice)
    stack:mark(trait.charge, n.charge and not n.ranged)
    stack:mark(trait.overWalls, n.overWalls)
    stack:mark(trait.farShot, n.longShot)
    stack:mark(trait.closeShot, n.closeShot)
    stack:mark(trait.fearsome, n.fear)
    regenerates:mark(stack, n.regeneration)
    stack:mark(trait.revivable, Commanders.enhanced())
    if n.ranged then stack.shots = n.shots end
    stack.casts = n.casts
    stack.spell = n.spell
    if n.spell >= spell.first then
        stack.spellRank = n.spellRank
        stack.spellPower = n.power
    end
    shield:set(stack, n.block)
    pierce:set(stack, n.penetration)
    paralyze:set(stack, n.paralyze)
    stare:set(stack, if n.deathStare then level else 0)
    poison:mark(stack, n.poison)
    absorb:set(stack, n.absorb)
    counters:set(stack, n.counters)
    second:set(stack, n.additional + 1)
    local kept: C.Saved = if n.ward == "mirror" then spell.backlash
        elseif n.ward == "fireShield" then spell.fireShield else C.saved.none
    ward:set(stack, kept)
    if kept > C.saved.none then stack:affect(kept, 1000, C.mastery.expert) end
end

local function cell(row: Commanders.Line, values: {string}): string
    local enhanced = Commanders.enhanced() and not game.rules.classMedia
    return game:cell(if enhanced then "znpc00a.txt" else "znpc00.txt", row, Commanders.column.text, values) or ""
end

-- The abbreviations of the talents, `line.talentLetters`, have an order of their own.
local letters: {Commanders.Talent} = {
    talent.maximum, talent.paralyze, talent.regenerate, talent.unlimited, talent.charge, talent.twice, talent.pierce,
    talent.freeAttack, talent.fear, talent.shooting, talent.adjacent, talent.shield, talent.block, talent.stare,
    talent.flight,
}
local function describe(stack: W.Stack, c: Commander, n: Numbers.Numbers)
    local marks, learned = cell(line.talentLetters, {}), ""
    for i, id in ipairs(letters) do
        if Commanders.has(c.abilities, id) then learned ..= string.sub(marks, i, i) end
    end
    local text = cell(line.levelAndPower, {tostring(c.level + 1), tostring(n.displayPower)})
    text = cell(line.resistanceAndTalents, {text, tostring(n.resistance), learned})
    stack.powers = cell(line.casts, {text, cell(line.spellName + c.faction, {}), tostring(stack.casts)})
end

local function badges(stack: W.Stack, c: Commander)
    local marks = cell(line.talentLetters, {})
    for i, id in ipairs(letters) do
        if not Commanders.has(c.abilities, id) then continue end
        local a, b = Commanders.parents(id)
        stack:badge("dlg_npc3.def", 2 * id + 1, {
            cell(line.talentHint + 6 * a + b, {}), cell(line.talentText + 6 * a + b, {}), string.sub(marks, i, i),
        })
    end
end

-- A Hierophant brings First Aid Tents and an Ogre Leader Ballistas.
local function support(battle: W.Battle, side: C.Side, hero: W.Hero, c: Commander)
    local machine: Machines.Machine = if c.faction == class.ogre then "ballista" else "tent"
    if c.faction ~= class.ogre and c.faction ~= class.hierophant then return end
    local number = if machine == "tent" then c.level + 1 else (c.level + 1) // 4 + 1
    local limit = game.rules.extraMachines
    if limit > 0 then number = math.min(limit, number) end
    if Machines.absent(hero, machine) or (battle.surrounded and limit > 0) then return end
    local unit = Machines.creatures[machine]
    for _, one in ipairs(battle:stacks(side)) do
        if one.creature == unit then
            one.initial += number
            one.count += number
            return
        end
    end
    if battle.surrounded or (machine == "ballista" and side == C.side.defender and battle.fort > C.fort.none) then
        return
    end
    local places: {C.Hex} = if machine == "tent" then {153, 169} else {51, 67}
    battle:summon(side, unit, number, places[side + 1])
end

-- The game has added the hero's skills to the creature's own numbers.
local function outfit(stack: W.Stack, hero: W.Hero, c: Commander, n: Numbers.Numbers)
    local kind = assert(game:creature(stack.creature))
    local attack, defense = stack.attack - kind.attack, stack.defense - kind.defense
    stack.attack = math.max(0, n.attack + attack + attack * n.share // 100)
    stack.defense = math.max(0, n.defense + defense + defense * n.share // 100)
    stack.health = math.max(1, n.hp + stack.health - kind.health)
    stack.speed = math.max(0, n.speed + stack.speed - kind.speed)
    -- The least damage pushes the most up, so read both before writing.
    local low, high = n.low + stack.minDamage - kind.minDamage, n.high + stack.maxDamage - kind.maxDamage
    stack.maxDamage, stack.minDamage = math.max(0, high), math.max(0, low)
    empower(stack, n, c.level + 1)
    if hero:wears(C.item.elixirOfLife) and not stack:is(trait.undead) then regenerates:mark(stack, true) end
end

local function deploy(e: E.BattleSetup, _: E.BattleSetupResult)
    local battle = e.battle
    for side = C.side.attacker, C.side.defender do
        local hero = battle:hero(side)
        local c = Commanders.alive(hero)
        if not hero or not c or not hero.owner then continue end
        local hex = Hex.nearest(if side == C.side.attacker then 88 else 98, function(at) return battle:free(at) end)
        local stack = if hex then battle:summon(side, C.creature.paladinA + 9 * side + c.faction, 1, hex) else nil
        if not stack then continue end
        local n = Numbers.measure(c, hero:primary(C.primary.attack), hero:primary(C.primary.defense))
        local officer = if G.enabled("advanced_classes") then Officers.profile(hero, c) else nil
        if officer then Officers.deployed(officer, n) end
        outfit(stack, hero, c, n)
        if officer then Officers.fit(stack, officer) end
        describe(stack, c, n)
        badges(stack, c)
        mana:set(side, hero.mana)
        support(battle, side, hero, c)
    end
end

-- The paper estimate knows no companion.
local function engage(e: E.Engaging, r: E.EngagingResult)
    if e.people == 0 and not r.decided and (e.attacker or e.defender) then r.play = true end
end

-- A Temple Guardian gives back a part of the spell points that the hero has
-- spent since the last round.
local intelligence = {125, 150, 200}
local manaEffect = C.effect.magicChannelSuck
local function restore(battle: W.Battle, side: C.Side, stack: W.Stack, c: Commander)
    local hero = assert(battle:hero(side))
    if c.faction ~= class.guardian or stack.count ~= 1 or G.enabled("advanced_classes") then return end
    local lost = mana:get(side) - hero.mana
    if lost <= 0 then
        mana:set(side, hero.mana)
        return
    end
    local capacity = hero:primary(C.primary.knowledge) * 10
        * (intelligence[hero:skill(C.skill.intelligence)] or 100) // 100
    if hero.mana >= capacity then return end
    local share = lost * (20 + (c.level + 1) * 5) // 100
    hero.mana = math.min(32767, hero.mana + math.min(capacity - hero.mana, math.max(1, math.min(share, lost * 90 // 100))))
    mana:set(side, hero.mana)
    battle:showAt(manaEffect, if side == C.side.attacker then 0 else 16)
end

local function round(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle = e.battle
    for side = C.side.attacker, C.side.defender do
        for _, stack in ipairs(battle:stacks(side)) do
            if stack.alive and ward:on(stack) then stack:affect(ward:get(stack), 1000, C.mastery.expert) end
        end
        local stack = Commanders.stack(battle, side)
        local c = if stack and stack.alive then Commanders.of(battle:hero(side)) else nil
        if stack and c then restore(battle, side, stack, c) end
    end
end

-- The enhanced Guardian prays, and the Astral Spirit calls another elemental
-- each time. That belongs to every stack of the kind.
local function turn(e: E.StackTurn, _: E.StackTurnResult)
    local stack = e.stack
    if not Commanders.enhanced() or G.enabled("advanced_classes") or not Commanders.figure(stack.creature)
        or stack.spell < spell.first then return end
    local kind: Commanders.Class = (stack.creature - C.creature.paladinA) % 9
    if kind == class.guardian then
        stack.spell = spell.prayer
    elseif kind == class.spirit then
        stack.spell = G.roll(spell.summonFireElemental, spell.summonAirElemental)
    end
end

-- What a Commander beside the troops is worth to the computer.
local function worth(hero: W.Hero?): number
    local c = Commanders.alive(hero)
    return if hero and c
        then Numbers.measure(c, hero:rawPrimary(C.primary.attack), hero:rawPrimary(C.primary.defense)).worth else 0
end

local function replies(e: E.StackNumber, r: E.StackNumberResult)
    if counters:on(e.stack) then r.value += counters:get(e.stack) - 1 end
end

local function pierced(e: E.StackNumber, r: E.StackNumberResult)
    if e.other and pierce:on(e.other) then r.value = r.value * (100 - pierce:get(e.other)) // 100 end
end

local function weigh(e: E.StackNumber, r: E.StackNumberResult)
    if Commanders.leads(e.stack) then r.value = worth(e.stack.owner) end
end

local function resist(e: E.Damaging, r: E.DamagingResult)
    local target = e.target
    if absorb:on(target) then r.amount = r.amount * (100 - absorb:get(target)) // 100 end
end

local function heal(e: E.Regenerating, r: E.RegeneratingResult)
    if regenerates:on(e.stack) then r.amount = math.max(50, r.amount) end
end

local function block(e: E.Landing, r: E.LandingResult)
    if r.blocked or not shield:on(e.stack) or G.roll(1, 100) > shield:get(e.stack) then return end
    r.blocked = true
    e.stack:show(C.effect.officerBlock)
    ui:log(game:cell("znpc00.txt", line.blocked, Commanders.column.text) or "")
end

-- A blow may paralyze, which also keeps the target from striking back. After
-- it a stare kills by the level of the one who looks, or poisons.
local deathStareOne, deathStareMany = C.phrase.deathStareOneFormat, C.phrase.deathStareManyFormat
local function strike(e: E.Attacked, r: E.AttackedResult)
    local source, target = e.source, e.target
    if not target.alive then return end
    local frozen = false
    if paralyze:on(source) and G.roll(1, 100) > 100 - paralyze:get(source)
        and not target:resist(spell.paralyze, source.control) then
        frozen = target:affect(spell.paralyze, 3, C.mastery.none)
        if frozen then r.silence = true end
    end
    if not stare:on(source) or not target:is(trait.alive) then return end
    local kills = stare:get(source) // math.max(1, target.tier)
    if not poison:on(source) then
        kills = math.min(kills, target.count)
        if frozen or kills == 0 then return end
        ui:log(if kills == 1 then game:phrase(deathStareOne, {target.name, source.name}) or ""
            else game:phrase(deathStareMany, {tostring(kills), target.name, source.name}) or "")
        ui:sound("Deathstr.wav")
        target:lose(kills * target.health - target.wound, C.effect.deathStare)
    elseif not G.enabled("advanced_classes") and (frozen or kills > 0) and G.roll(1, 100) <= 50
        and not target:resist(spell.poison, source.control) then
        -- With Advanced Classes poison resolves after the action instead.
        target:affect(spell.poison, 3, C.mastery.none)
    end
end

-- The second spell of an enhanced Commander follows its own, and the text
-- about the stack counts the casts that are left.
local function cast(e: E.Ordered, _: E.OrderedResult)
    local stack = e.stack
    if not stack or e.order ~= "creatureSpell" then return end
    if second:on(stack) and stack.alive and e.hex >= 0 then
        stack:cast(second:get(stack) - 1, e.hex, stack.spellRank, stack.spellPower)
    end
    local hero = if Commanders.leads(stack) then stack.owner else nil
    local c = Commanders.of(hero)
    if hero and c then
        describe(stack, c, Numbers.measure(c, hero:primary(C.primary.attack), hero:primary(C.primary.defense)))
    end
end

local function company(e: E.HeroNumber, r: E.HeroNumberResult)
    r.value += worth(e.hero)
end

local function aim(e: E.HeroNumber, r: E.HeroNumberResult)
    local c = Commanders.alive(e.hero)
    if c and c.faction == class.ogre then r.value = math.max(C.flag.yes, r.value) end
end

-- The survivors still stand. If the battle is fought again this is undone.
local function decide(e: E.BattleEnded, _: E.BattleEndedResult)
    local battle = e.battle
    for side = C.side.attacker, C.side.defender do
        local stack, hero = Commanders.stack(battle, side), battle:hero(side)
        if stack and hero then
            Service.fate:set(hero, if stack.alive then Roster.outcome.stood else Roster.outcome.fell)
        end
    end
end

-- A hero whose levels nobody looked at after the battle.
local function finish(e: E.HeroFought, _: E.HeroFoughtResult)
    Service.settle(e.hero)
end

return table.freeze({
    empower = empower, deploy = deploy, engage = engage, round = round, turn = turn, resist = resist,
    heal = heal, block = block, replies = replies, pierced = pierced, weigh = weigh, strike = strike, cast = cast, company = company, aim = aim, decide = decide, finish = finish,
})
