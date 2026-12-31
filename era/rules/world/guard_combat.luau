--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Combat = require("../api/combat")
local N = require("../api/numbers")
local W = require("../api/world")
local U, S, trait = C.creature, C.spell, C.trait
local Guard = require("./guard_helpers")
local State = require("../api/state")
local Commanders = require("../heroes/commanders")
local Numbers = require("../heroes/commander_numbers")
local Battle = require("../heroes/commander_battle")
local Sheet = require("../heroes/commander_sheet")

local function tactical(e: E.Engaging, r: E.EngagingResult)
    if e.people == 0 and not e.defendingPlayer and not e.defender and e.attacker and not e.empty then r.play = true end
end

-- The spell of a captain and the talents that it gets one after the other, by
-- its class.
local spells = {
    S.cure, S.shield, S.precision, S.fireShield, S.haste, S.bloodlust, S.stoneSkin, S.haste, S.counterstrike}
local talent = Commanders.talent
local powers: {{Commanders.Talent}} = {
    {talent.charge, talent.maximum, talent.pierce, talent.block, talent.twice, talent.shooting},
    {talent.unlimited, talent.pierce, talent.regenerate, talent.paralyze, talent.block, talent.shooting},
    {talent.unlimited, talent.maximum, talent.regenerate, talent.twice, talent.block, talent.shooting},
    {talent.flight, talent.unlimited, talent.shield, talent.pierce, talent.paralyze, talent.shooting},
    {talent.maximum, talent.fear, talent.twice, talent.freeAttack, talent.stare, talent.shooting},
    {talent.charge, talent.pierce, talent.fear, talent.block, talent.twice, talent.shooting},
    {talent.maximum, talent.pierce, talent.fear, talent.twice, talent.charge, talent.shooting},
    {talent.shield, talent.fear, talent.adjacent, talent.regenerate, talent.paralyze, talent.shooting},
    {talent.flight, talent.unlimited, talent.charge, talent.adjacent, talent.regenerate, talent.freeAttack},
}
local symbols = "DOMNSEAIB2PRGCF"
local talentsOf = State.side("guard.captain") :: State.Saved<C.Side, C.Saved> -- the talents of the captain, plus 1
local function captainOf(class: number, bits: number): Numbers.Numbers
    local week = math.clamp((W.game.day - 1) // 7, 1, 120)
    local veteran = G.enabled("veteran_guards")
    local s = Numbers.blank()
    s.casts = 1
    s.attack = 6 + (if veteran then 4 else 2) * week
    s.defense = s.attack
    s.hp = 50 + (if veteran then 100 else 50) * week
    s.high = 9 + (if veteran then 12 else 2) * week
    s.low = if Commanders.has(bits, Commanders.talent.maximum) then s.high else s.high // 2
    s.speed = 6 + week // 3
    s.spell = spells[class]
    s.power = math.min(6, 2 + week // 3)
    s.displayPower = s.power
    s.resistance = math.min(100, 3 + 2 * week)
    s.next = Commanders.nextLevel(0)
    s.ranged = Commanders.has(bits, Commanders.talent.shooting)
    Numbers.talents(bits, false, false, s)
    return s
end

-- The seventh place of a creature bank can hold a captain. All creatures of
-- that sort beside it fight with its numbers.
local function captainIn(battle: W.Battle): W.Stack?
    local place = battle.place
    if battle:hero(C.side.defender) or battle:player(C.side.defender) or not place
        or Guard.encounter(place.kind, place.subtype) ~= "bank" then
        return nil
    end
    for _, stack in ipairs(battle:stacks(C.side.defender)) do
        if stack.slot == 7 and Combat.commands(stack.creature, C.side.defender) then return stack end
    end
    return nil
end

local function appoint(stack: W.Stack, s: Numbers.Numbers)
    stack.attack, stack.defense = s.attack, s.defense
    stack.maxDamage = s.high
    stack.minDamage = s.low
    stack.speed, stack.health = s.speed, s.hp
    Battle.empower(stack, s, 1)
end

local function captains(e: E.BattleSetup, _: E.BattleSetupResult)
    local captain = captainIn(e.battle)
    if not captain then return end
    local class = 1 + C.creatures.commanderFaction(captain.creature)
    local week = math.clamp((W.game.day - 1) // 7, 1, 120)
    local bits, info = 0, T.guard_growth.abilities()
    for i = 1, math.min(6, 1 + week // 3) do
        local power = powers[class][i]
        bits = N.with(bits, power)
        info ..= " " .. string.sub(symbols, power + 1, power + 1)
    end
    talentsOf:set(C.side.defender, bits + 1)
    for _, stack in ipairs(e.battle:stacks(C.side.defender)) do
        if Commanders.figure(stack.creature) then appoint(stack, captainOf(class, bits)) end
    end
    captain.powers = info
end

local function inspect(e: E.Inspecting, r: E.InspectingResult)
    local stack, battle = e.stack, W.game.battle
    if not stack or not battle or stack.side ~= C.side.defender or not Commanders.figure(stack.creature) then return end
    local bits = talentsOf:get(C.side.defender) - 1
    if bits < 0 then return end
    local captain = captainIn(battle)
    if not captain then return end
    local class = C.creatures.commanderFaction(captain.creature)
    r.handled = true
    local c = Commanders.none(class)
    c.status, c.abilities = "alive", bits
    Sheet.captain(c, captainOf(1 + class, bits))
end

local airShield = {
    U.skeleton, U.skeletonWarrior, U.wight, U.wraith, U.ghost, U.boneDragon,
    U.ghostDragon, U.airElemental, U.stormElemental,
}
local antiMagic = {U.genie, U.masterGenie, U.efreeti, U.efreetSultan, U.ogreMage, U.santaGremlin}
local fireShield = {U.fireElemental, U.firebird}
local strongFireShield = {U.energyElemental, U.phoenix}
local function enchant(stack: W.Stack, creature: W.Creature)
    local id, rounds = stack.creature, 100
    local highest = creature.tier == 7
    if highest then stack:mark(trait.immuneToMindSpells, true) end
    if (highest and creature.faction == C.faction.inferno) or id == U.hellBaron then
        stack:mark(trait.immuneToFireSpells, true)
    end
    if creature.living then stack:affect(S.bless, rounds, C.mastery.expert) end
    if stack:is(trait.shootingArmy) then stack:affect(S.precision, rounds, C.mastery.expert) end
    if table.find(airShield, id) then
        stack:affect(S.airShield, rounds, C.mastery.expert)
    elseif table.find(antiMagic, id) then
        stack:affect(S.antiMagic, rounds, C.mastery.advanced)
    elseif table.find(fireShield, id) then
        stack:affect(S.fireShield, rounds, C.mastery.basic)
    elseif table.find(strongFireShield, id) then
        stack:affect(S.fireShield, rounds, C.mastery.advanced)
    end
end

-- Guards grow with the days.
local function harden(stack: W.Stack)
    local day, veteran = W.game.day, G.enabled("veteran_guards")
    local gain = math.min(100, 1 + day // (if veteran then 4 else 14))
    stack.attack += gain
    stack.defense += gain
    stack.health = math.min(1000000, stack.health * (100 + 5 * gain) // 100)
    local speed = if day >= (if veteran then 57 else 85) then 1 else 0
    if veteran and day >= 169 then speed += 1 end
    if speed > 0 then stack.speed += speed end
    local creature = W.game:creature(stack.creature)
    if creature then enchant(stack, creature) end
end

local supportSpells: {C.Spell} = {
    S.magicMirror, S.bless, S.bloodlust, S.precision, S.stoneSkin, S.prayer, S.mirth, S.fortune, S.haste, S.slayer,
    S.frenzy, S.counterstrike}
-- The shields, the four protections and Anti-Magic.
local function shielding(id: C.Spell): boolean
    return id >= S.shield and id <= S.antiMagic
end
local supportCasters = {U.ogreMage, U.iceElemental, U.magmaElemental, U.stormElemental, U.energyElemental}
local function silence(stack: W.Stack)
    if stack.casts <= 0 then return end
    local spell = stack.spell
    if shielding(spell) or table.find(supportSpells, spell)
        or table.find(supportCasters, stack.creature) then
        stack.casts = 0
    end
end

local function prepare(stack: W.Stack)
    if G.enabled("silence_guards") then silence(stack) end
    if G.enabled("hardened_guards") and C.creatures.soldier(stack.creature) then harden(stack) end
end

-- The attempt in which the guards were prepared. A battle can be fought again.
local prepared = State.battle("guard_growth.attempt")
local function placed(e: E.BattleStarted, _: E.BattleStartedResult)
    local battle = e.battle
    if Guard.around(battle) == "other" then return end
    prepared:set(battle, battle.attempt)
    for _, stack in ipairs(battle:stacks(C.side.defender)) do
        if stack.alive and not stack:is(trait.summoned) then prepare(stack) end
    end
end

-- Whoever comes to their help later is prepared as well, summoned creatures
-- at once.
local function joined(e: E.StackEntered, _: E.StackEnteredResult)
    local battle, stack = e.battle, e.stack
    if stack.side ~= C.side.defender or Guard.around(battle) == "other" then return end
    if stack:is(trait.summoned) or prepared:get(battle) == battle.attempt then prepare(stack) end
end

-- Neutral troops begin the battle under good spells. Draw once for the
-- army, then fit the spell to each stack.
local function buffs(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle = e.battle
    if battle.round ~= 1 or not battle:hero(C.side.attacker) or battle:player(C.side.defender) then return end
    local stacks: {W.Stack} = {}
    for _, stack in ipairs(battle:stacks(C.side.defender)) do
        if stack.alive and not stack:is(trait.summoned) and not stack:is(trait.clone) and not stack:is(trait.catapult) then
            table.insert(stacks, stack)
        end
    end
    if #stacks == 0 then return end
    local deck = {
        S.shield, S.airShield, S.fireShield, S.protectionFromAir, S.protectionFromFire, S.protectionFromWater,
        S.protectionFromEarth, S.magicMirror, S.bless, S.bloodlust, S.stoneSkin, S.prayer, S.mirth, S.fortune, S.haste,
        S.slayer, S.counterstrike}
    for i = 1, if G.enabled("veteran_guards") then 4 else 2 do
        local pos = 1 + G.roll(i - 1, #deck - 1)
        deck[i], deck[pos] = deck[pos], deck[i]
        for _, stack in ipairs(stacks) do
            local spell = deck[i]
            if spell == S.bloodlust and stack:is(trait.shootingArmy) then spell = S.precision end
            if stack:is(trait.undead) then
                if spell == S.bless then spell = S.stoneSkin end
                if spell == S.prayer then spell = S.fortune end
                if spell == S.mirth then spell = S.shield end
            end
            stack:affect(spell, 50, C.mastery.basic)
        end
    end
end

return table.freeze({
    captains = captains, inspect = inspect,
    tactical = tactical, placed = placed, joined = joined, buffs = buffs,
})
