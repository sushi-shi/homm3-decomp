--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local U, trait = C.creature, C.trait
local Guard = require("./guard_helpers")
local State = require("../api/state")
local Commanders = require("../heroes/commanders")
local Numbers = require("../heroes/commander_numbers")
local Battle = require("../heroes/commander_battle")
local Sheet = require("../heroes/commander_sheet")

local function tactical(e: E.Engaging, r: E.EngagingResult)
    if e.people == 0 and not e.defendingPlayer and not e.defender and e.attacker and not e.empty then r.play = true end
end

local spells = {37, 27, 44, 29, 53, 43, 46, 53, 58}
local powers = {
    {13, 2, 0, 8, 9, 4}, {5, 0, 11, 10, 8, 4}, {5, 2, 11, 9, 8, 4},
    {14, 5, 7, 0, 10, 4}, {2, 1, 9, 3, 12, 4}, {13, 0, 1, 8, 9, 4},
    {2, 0, 1, 9, 13, 4}, {7, 1, 6, 11, 10, 4}, {14, 5, 13, 6, 11, 3},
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
    if battle:hero(1) or battle:player(1) or not place or Guard.encounter(place.kind, place.subtype) ~= "bank" then
        return nil
    end
    for _, stack in ipairs(battle:stacks(1)) do
        if stack.slot == 7 and stack.creature >= U.paladinD and stack.creature <= U.astralSpiritD then return stack end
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
    local class = 1 + captain.creature - U.paladinD
    local week = math.clamp((W.game.day - 1) // 7, 1, 120)
    local bits, info = 0, T.guard_growth.abilities()
    for i = 1, math.min(6, 1 + week // 3) do
        local power = powers[class][i]
        bits = bit32.bor(bits, bit32.lshift(1, power))
        info ..= " " .. string.sub(symbols, power + 1, power + 1)
    end
    talentsOf:set(1, bits + 1)
    for _, stack in ipairs(e.battle:stacks(1)) do
        if Commanders.figure(stack.creature) then appoint(stack, captainOf(class, bits)) end
    end
    captain.powers = info
end

local function inspect(e: E.Inspecting, r: E.InspectingResult)
    local stack, battle = e.stack, W.game.battle
    if not stack or not battle or stack.side ~= 1 or not Commanders.figure(stack.creature) then return end
    local bits = talentsOf:get(1) - 1
    if bits < 0 then return end
    local captain = captainIn(battle)
    if not captain then return end
    local class = captain.creature - U.paladinD
    r.handled = true
    local c = Commanders.none(class)
    c.status, c.abilities = "alive", bits
    Sheet.captain(c, captainOf(1 + class, bits))
end

local airShield = {
    U.skeleton, U.skeletonWarrior, U.wight, U.wraith, U.ghost, U.boneDragon,
    U.ghostDragon, U.airElemental, U.stormElemental,
}
local antiMagic = {U.genie, U.caliph, U.efreet, U.efreetSultan, U.ogreMage, U.santaGremlin}
local fireShield = {U.fireElemental, U.firebird}
local strongFireShield = {U.energyElemental, U.phoenix}
local function enchant(stack: W.Stack, creature: W.Creature)
    local id, rounds = stack.creature, 100
    local highest = creature.tier == 7
    if highest then stack:mark(trait.immuneToMindSpells, true) end
    if (highest and creature.faction == C.faction.inferno) or id == U.hellBaron then stack:mark(trait.immuneToFireSpells, true) end
    if creature.living then stack:affect(C.spell.bless, rounds, 3) end
    if stack:is(trait.shootingArmy) then stack:affect(C.spell.precision, rounds, 3) end
    if table.find(airShield, id) then
        stack:affect(C.spell.airShield, rounds, 3)
    elseif table.find(antiMagic, id) then
        stack:affect(C.spell.antiMagic, rounds, 2)
    elseif table.find(fireShield, id) then
        stack:affect(C.spell.fireShield, rounds, 1)
    elseif table.find(strongFireShield, id) then
        stack:affect(C.spell.fireShield, rounds, 2)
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

local supportSpells: {C.Spell} = {36, 41, 43, 44, 46, 48, 49, 51, 53, 55, 56, 58}
local supportCasters = {U.ogreMage, U.iceElemental, U.magmaElemental, U.stormElemental, U.energyElemental}
local function silence(stack: W.Stack)
    if stack.casts <= 0 then return end
    local spell = stack.spell
    if (spell >= 27 and spell <= 34) or table.find(supportSpells, spell) or table.find(supportCasters, stack.creature) then
        stack.casts = 0
    end
end

local function prepare(stack: W.Stack)
    if G.enabled("silence_guards") then silence(stack) end
    if G.enabled("hardened_guards") and Guard.soldier(stack.creature) then harden(stack) end
end

-- The attempt in which the guards were prepared. A battle can be fought again.
local prepared = State.battle("guard_growth.attempt")
local function placed(e: E.BattleStarted, _: E.BattleStartedResult)
    local battle = e.battle
    if Guard.around(battle) == "other" then return end
    prepared:set(battle, battle.attempt)
    for _, stack in ipairs(battle:stacks(1)) do
        if stack.alive and not stack:is(trait.summoned) then prepare(stack) end
    end
end

-- Whoever comes to their help later is prepared as well, summoned creatures
-- at once.
local function joined(e: E.StackEntered, _: E.StackEnteredResult)
    local battle, stack = e.battle, e.stack
    if stack.side ~= 1 or Guard.around(battle) == "other" then return end
    if stack:is(trait.summoned) or prepared:get(battle) == battle.attempt then prepare(stack) end
end

-- Neutral troops begin the battle under good spells. Draw once for the
-- army, then fit the spell to each stack.
local function buffs(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle = e.battle
    if battle.round ~= 1 or not battle:hero(0) or battle:player(1) then return end
    local stacks: {W.Stack} = {}
    for _, stack in ipairs(battle:stacks(1)) do
        if stack.alive and not stack:is(trait.summoned) and not stack:is(trait.clone) and not stack:is(trait.catapult) then
            table.insert(stacks, stack)
        end
    end
    if #stacks == 0 then return end
    local deck = {27, 28, 29, 30, 31, 32, 33, 36, 41, 43, 46, 48, 49, 51, 53, 55, 58}
    for i = 1, if G.enabled("veteran_guards") then 4 else 2 do
        local pos = 1 + G.roll(i - 1, #deck - 1)
        deck[i], deck[pos] = deck[pos], deck[i]
        for _, stack in ipairs(stacks) do
            local spell = deck[i]
            if spell == 43 and stack:is(trait.shootingArmy) then spell = 44 end
            if stack:is(trait.undead) then
                if spell == 41 then spell = 46 end
                if spell == 48 then spell = 51 end
                if spell == 49 then spell = 27 end
            end
            stack:affect(spell, 50, 1)
        end
    end
end

return table.freeze({
    captains = captains, inspect = inspect,
    tactical = tactical, placed = placed, joined = joined, buffs = buffs,
})
