--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local H = require("../api/hex")
local N = require("../api/numbers")
local W = require("../api/world")
local State = require("../api/state")
local Rituals = require("../scenario/relic_rituals")
local Traits = require("./combat_traits")
local Lines = require("./rank_lines")
local Ranks = require("./stack_ranks")
local Reports = require("./rank_report")
local Numbers = require("./talent_numbers")
local Training = require("./troop_training")
local game, ui, unit, spell, trait, effect = W.game, W.ui, C.creature, C.spell, C.trait, C.effect

-- What creatures do in a battle by their nature, with their experience or
-- under a banner: wards, reinforcements, spells around a blow and the blows
-- that never land.

-- The rows of zmess00.txt that tell of a bite.
type Message = number
local message = table.freeze({turnedByOne = 235, turnedByMany = 236})

-- A line of WoG's own texts in the battle log. The values take the places of
-- its %s and %d in turn.
local function say(sheet: string, row: number, column: number, values: {string})
    local text = game:cell(sheet, row, column, values)
    if text and text ~= "" then ui:log(text) end
end

-- ------------------------------------------------------------- auras

local function holds(battle: W.Battle, side: number, id: number): boolean
    for _, stack in ipairs(battle:stacks(side)) do
        if stack.slot > C.row.none and stack.creature == id then return true end
    end
    return false
end

local function signedByte(n: number): number
    return (n + 128) % 256 - 128
end

-- The two sides act in order. A Blood Dragon takes precedence over a
-- Dracolich. The Baron can only lower the opposing hero's luck to zero.
local function auras(e: E.BattleSetup, _: E.BattleSetupResult)
    -- That option lets the same creatures work during the whole battle.
    if G.enabled("creature_auras") then return end
    local battle = e.battle
    for side = C.side.attacker, C.side.defender do
        local ours, theirs = battle:hero(side), battle:hero(1 - side)
        if ours then
            if holds(battle, side, unit.supremeArchangel) then ours.moraleBonus = signedByte(ours.moraleBonus + 1) end
            if holds(battle, side, unit.ghostBehemoth) then ours.luckBonus = signedByte(ours.luckBonus + 2) end
        end
        if theirs then
            if holds(battle, side, unit.hellBaron) then theirs.luckBonus = math.max(0, theirs.luckBonus - 1) end
            if holds(battle, side, unit.bloodDragon) then
                theirs.moraleBonus = signedByte(theirs.moraleBonus - 2)
            elseif holds(battle, side, unit.dracolich) then
                theirs.moraleBonus = signedByte(theirs.moraleBonus - 1)
            end
        end
    end
end

-- ------------------------------------------------------------- wards

local innate: {[number]: number} = {
    [unit.lordOfThunder] = spell.airShield,
    [unit.arcticSharpshooter] = spell.airShield,
    [unit.fireMessenger] = spell.protectionFromFire,
    [unit.earthMessenger] = spell.protectionFromEarth,
    [unit.airMessenger] = spell.protectionFromAir,
    [unit.waterMessenger] = spell.protectionFromWater,
    [unit.warZealot] = spell.backlash,
    [unit.sylvanCentaur] = spell.mirth,
}

local function ward(stack: W.Stack)
    local id = stack.creature
    local natural = innate[id]
    if natural then
        stack:affect(natural, 1000, C.mastery.expert)
    elseif id == unit.sacredPhoenix or id == unit.hellSteed or id == unit.lavaSharpshooter then
        stack:affect(spell.fireShield, 1000, C.mastery.basic)
        if id == unit.sacredPhoenix then stack:affect(spell.slayer, 1000, C.mastery.expert) end
    end
    if Rituals.blessed(id) then stack:affect(spell.prayer, 1000, C.mastery.expert) end
end

-- An enchantment of a rank stays for the battle. From the fourth level on it
-- reaches the whole side, which may resist it from the fifth on. A promotion
-- grants only what is new.
local function enchant(battle: W.Battle, stack: W.Stack, before: Training.Grade)
    local f = Ranks.of(stack)
    for _, line in ipairs(f.lines) do
        if line.kind ~= "s" then continue end
        local level: Lines.Enchantment = Lines.at(line, f.rank)
        if level == Lines.enchantment.none or line.detail > spell.acidBreathDefense or (before >= Training.grade.basic and Lines.at(line, before) >= level) then continue end
        local rank = math.min(level, C.mastery.expert)
        if level < Lines.enchantment.army or level == Lines.enchantment.othersMayResist then stack:affect(line.detail, 999, rank) end
        if level < Lines.enchantment.army then continue end
        for side = C.side.attacker, C.side.defender do
            for _, ally in ipairs(battle:stacks(side)) do
                if not ally.alive or ally.control ~= stack.control then continue end
                if level > Lines.enchantment.army and ally:resist(line.detail, stack.control) then continue end
                ally:affect(line.detail, 999, rank)
            end
        end
    end
end

-- Reinforcements appear beside the stack: before it first, then at its back.
local ahead = {H.east, H.northeast, H.southeast, H.northwest, H.southwest, H.west}
local behind = {H.west, H.northwest, H.southwest, H.northeast, H.southeast, H.east}
local function call(battle: W.Battle, stack: W.Stack, id: number, count: number): W.Stack?
    for i, direction in ipairs(if stack.side == C.side.attacker then ahead else behind) do
        local hex = H.neighbor(if i <= 3 then stack.front else stack.hex, direction)
        if hex and battle:free(hex) then
            local new = battle:summon(stack.side, id, count, hex)
            if new then return new end
        end
    end
    return nil
end

-- u comes in the first round, U every fourth from the first on, and l is a
-- clone of its own kind that comes every round.
local function reinforce(battle: W.Battle, stack: W.Stack)
    local f, round = Ranks.of(stack), battle.round
    if stack.slot == C.row.none or not H.valid(stack.hex) then return end
    for _, line in ipairs(f.lines) do
        if (line.kind ~= "u" or round ~= 1) and (line.kind ~= "U" or round % 4 ~= 1) and line.kind ~= "l" then continue end
        local count = Lines.truncate(stack.count * Lines.at(line, f.rank) / 100 + 0.5)
        if count < 1 or line.detail > unit.dracolich then continue end
        local new = call(battle, stack, line.detail, count)
        if new and line.kind == "l" then new:fade() end
    end
end

local function begin(e: E.BattleSetup, _: E.BattleSetupResult)
    for side = C.side.attacker, C.side.defender do
        for _, stack in ipairs(e.battle:stacks(side)) do
            if not stack.alive then continue end
            ward(stack)
            enchant(e.battle, stack, Training.grade.none)
        end
    end
end

local function round(e: E.RoundStarted, _: E.RoundStartedResult)
    for side = C.side.attacker, C.side.defender do
        for _, stack in ipairs(e.battle:stacks(side)) do
            if not stack.alive then continue end
            ward(stack)
            reinforce(e.battle, stack)
        end
    end
end

-- What a higher rank brings at once.
local function promoted(battle: W.Battle, stack: W.Stack, before: Training.Grade)
    Numbers.abilities(stack)
    enchant(battle, stack, before)
end

-- ---------------------------------------------- the friends of a Gremlin

--       NW NE
--      W  @  E     six small stacks around the leader, who wait where they
--       SW SE      are until he falls
local around = {H.east, H.west, H.southwest, H.northwest, H.southeast, H.northeast}
local leader = State.stack("talents.leader")
local pace = State.stack("talents.pace")
-- A Henchman can bring more of them.
local crowd = State.stack("henchmen.guards")

local function escort(battle: W.Battle, stack: W.Stack)
    local f, hero = Ranks.of(stack), stack.owner
    local id, count = unit.apprenticeGremlin, N.single(stack.initial)
    if hero then
        id = hero.profession // 2 * 14
        if id == unit.centaur then
            id = unit.dwarf
            count = math.max(1, stack.initial // 2)
        elseif id == unit.airElemental then
            id = unit.pixie
        end
    end
    for _, line in ipairs(f.lines) do
        if line.kind ~= "G" then continue end
        if line.detail == string.byte("=") then
            if Lines.at(line, f.rank) :: Lines.Grant == Lines.grant.yes then id += 1 end
        else
            count = Lines.modify(count, line, f.rank)
        end
    end
    local each = N.bounded(Lines.truncate(count))
    if each < 1 or id > unit.dracolich then return end
    each = math.min(N.maximum, each * math.max(1, crowd:get(stack)))
    for _, direction in ipairs(around) do
        local hex = H.neighbor(stack.hex, direction)
        local guard = if hex and battle:free(hex) then battle:summon(stack.side, id, each, hex) else nil
        if not guard then continue end
        leader:set(guard, stack.id)
        pace:set(guard, guard.speed)
        guard.speed = 0
    end
end

local function gather(e: E.BattleStarted, _: E.BattleStartedResult)
    for side = C.side.attacker, C.side.defender do
        for _, stack in ipairs(e.battle:stacks(side)) do
            if stack.alive and stack.creature == unit.santaGremlin and leader:get(stack) == C.saved.none then escort(e.battle, stack) end
        end
    end
end

local function release(e: E.TroopsLost, _: E.TroopsLostResult)
    if e.stack.alive or e.stack.creature ~= unit.santaGremlin then return end
    for _, guard in ipairs(e.battle:stacks(e.stack.side)) do
        if leader:get(guard) == e.stack.id then
            leader:set(guard, C.saved.none)
            guard.speed += pace:get(guard)
        end
    end
end

-- ------------------------------------------------ spells around a blow

-- Expert, advanced and basic casts take turns. Each cast spends its own
-- resistance roll before the next line.
local function cast(battle: W.Battle, actor: W.Stack, target: W.Stack, order: string, extra: Lines.Line?)
    local f = Ranks.of(actor)
    if f.rank < Training.grade.basic or not (battle:human(C.side.attacker) or battle:human(C.side.defender)) then return end
    for pass = 1, #order do
        local kind = string.sub(order, pass, pass)
        local lines: Lines.Lines = if extra and kind == "k" then table.clone(f.lines) else f.lines
        if extra and kind == "k" then table.insert(lines, extra) end
        for _, line in ipairs(lines) do
            if line.kind ~= kind then continue end
            local percent = Lines.at(line, f.rank)
            if percent == 0 or line.detail > spell.acidBreathDefense or G.roll(1, 100) > percent then continue end
            -- An Earthquake only shakes the walls of a town.
            if line.detail == spell.earthquake and (actor.control ~= C.side.attacker or not battle.town) then continue end
            if not actor.alive or not target.alive then return end
            actor:cast(line.detail, target.hex, 4 - pass, 3)
        end
    end
end

local function before(e: E.Ordering, _: E.OrderingResult)
    local actor, target = e.stack, e.target
    if (e.order ~= "melee" and e.order ~= "shoot") or not actor or not target or e.battle.placement then return end
    if e.order == "melee" then Traits.enrage(actor, actor:effect(spell.berserk)) end
    cast(e.battle, actor, target, "pJj")
end

-- Ordered pairs of spell and weight. A target's immunities can change
-- the sum, so each row is sampled only after filtering for this strike.
local sorcery: {{{C.Amount}}} = {
    {{spell.weakness,25},{spell.disruptiveRay,25},{spell.misfortune,25},{spell.disease,25}},
    {{spell.muckAndMire,20},{spell.curse,20},{spell.dispelHelpful,20},{spell.misfortune,10},
        {spell.disruptiveRay,10},{spell.disease,10},{spell.weakness,10}},
    {{spell.poison,15},{spell.sorrow,15},{spell.acidBreathDefense,15},{spell.forgetfulness,15},
        {spell.muckAndMire,8},{spell.curse,8},{spell.dispelHelpful,8},{spell.misfortune,8},
        {spell.disruptiveRay,8},{spell.disease,8},{spell.weakness,8}},
    {{spell.hypnotize,4},{spell.blind,4},{spell.berserk,4},{spell.age,4},{spell.poison,11},
        {spell.sorrow,11},{spell.acidBreathDefense,11},{spell.forgetfulness,11},{spell.muckAndMire,8},
        {spell.curse,8},{spell.dispelHelpful,8},{spell.misfortune,8},{spell.disruptiveRay,8},
        {spell.disease,8},{spell.weakness,8}},
}

-- What the weapon itself does when it hits.
local function weapon(actor: W.Stack, target: W.Stack, shot: boolean)
    if not shot and actor.creature == unit.hellSteed then
        actor:cast(spell.fireWall, target.hex, C.mastery.none, 3)
    elseif shot and actor.creature == unit.sorceress then
        local n = actor.count
        if n < 40 and G.roll(1, 100) >= n * 2 + 20 then return end
        local choices, total = {} :: {{number}}, 0
        for _, pair in ipairs(sorcery[if n < 10 then 1 elseif n < 20 then 2 elseif n < 50 then 3 else 4]) do
            if target:accepts(pair[1], actor.control) then
                table.insert(choices, pair)
                total += pair[2]
            end
        end
        if total == 0 then return end
        local pick = G.roll(0, total - 1)
        for _, pair in ipairs(choices) do
            if pick < pair[2] then
                actor:cast(pair[1], target.hex, C.mastery.none, 3)
                return
            end
            pick -= pair[2]
        end
    end
end

-- A sure spell needs no die.
local function impact(actor: W.Stack, target: W.Stack)
    local f = Ranks.of(actor)
    for _, line in ipairs(f.lines) do
        if line.kind ~= "c" then continue end
        local percent = Lines.at(line, f.rank)
        if percent == 0 or line.detail > spell.acidBreathDefense or (percent < 100 and G.roll(1, 100) > percent) then continue end
        if not actor.alive or not target.alive then return end
        actor:cast(line.detail, target.hex, C.mastery.none, 3)
    end
end

local function canTurn(id: number): boolean
    if id == unit.werewolf then return false end
    if id >= unit.azureDragon and id <= unit.rustDragon then return false end
    if id >= unit.supremeArchangel and id <= unit.sacredPhoenix then return false end
    if id >= unit.emissaryOfWar and id <= unit.emissaryOfLore then return false end
    return id < unit.paladinA or id > unit.astralSpiritD
end

-- The bite of a Werewolf turns the victims into Werewolves, more often under
-- the full moon, which also drives the Werewolves mad on their own turn.
local function bite(battle: W.Battle, wolf: W.Stack, victim: W.Stack)
    local night = game.day % 28
    local moon = battle.active == wolf and night >= 14 and night <= 16
    if moon then
        wolf:show(effect.berserk)
        wolf:affect(spell.berserk, 2, C.mastery.expert)
        Traits.enrage(wolf, 2)
    end
    if not canTurn(victim.creature) or not victim:is(trait.alive) or not victim.alive then return end
    local chance: C.Amount = if moon then 40 else 20
    local kind = game:creature(wolf.creature)
    if G.roll(1, 100) > chance or not kind or kind.health <= 0 then return end
    local count = N.bounded(math.max(1, victim.health * victim.count // kind.health))
    local name = victim.name
    if not victim:become(unit.werewolf, count) then return end
    victim:show(effect.sacrificeSlay)
    say("zmess00.txt", if wolf.count == 1 then message.turnedByOne :: Message else message.turnedByMany :: Message, C.textColumn.first,
        {wolf.name, name, victim.name})
end

-- Titan's Thunder also strikes after a blow of trained troops.
local function thunder(actor: W.Stack): Lines.Line?
    local hero = actor.owner
    if not G.enabled("advanced_classes") or not hero or actor.slot == C.row.none or actor.creature >= unit.catapult
        or not hero:wears(C.item.titansThunder) or #Ranks.of(actor).lines >= Lines.most then return nil end
    return Lines.plain("k", spell.titansLightningBolt, 25)
end

local function after(e: E.Attacked, r: E.AttackedResult)
    local battle, actor, target = e.battle, e.source, e.target
    if Traits.struck(e) then r.silence = true end
    if battle.active == actor and actor.alive and target.alive then
        weapon(actor, target, e.ranged)
        impact(actor, target)
    end
    if e.ranged or not actor.alive then return end
    if actor.creature == unit.werewolf then bite(battle, actor, target) end
    if target.alive then cast(battle, actor, target, "aKk", thunder(actor)) end
end

-- ------------------------------------------------- blows that are held off

local function block(e: E.Landing, r: E.LandingResult)
    local stack = e.stack
    local f = Ranks.of(stack)
    local percent: C.Amount = if stack.creature == unit.dracolich then 20 else 0
    local part: C.Amount, chance: C.Amount = 0, 0
    for _, line in ipairs(f.lines) do
        if line.kind == "B" then
            percent = Lines.truncate(Lines.modify(0, line, f.rank) + 0.5)
        elseif line.kind == "L" then
            -- Above 100 the detail gives the odds, below it the part
            -- of a successful blow that can be held off.
            if line.detail :: C.Amount >= 100 then
                chance, part = line.detail - 100, Lines.at(line, f.rank)
            else
                chance, part = Lines.at(line, f.rank), line.detail + 1
            end
        end
    end
    if percent ~= 0 and G.roll(1, 100) <= percent then
        r.blocked = true
        stack:show(effect.block)
        say("zcrexp.txt", Reports.phrase.blocked :: Reports.Phrase, Reports.column.text :: Reports.Column, {})
        return
    end
    if f.rank < Training.grade.basic then return end
    local held = chance > 0 and G.roll(1, 100) <= chance
    -- The analyzer loses the type of `part` after the loop above.
    local share: number = part or 0
    if f.order == Training.order.guard and G.roll(1, 100) <= 25 then
        share = if held then math.max(share, 50) else 50
        held = true
        chance = math.max(chance, 25)
    end
    if not held or share < 1 then return end
    stack:show(effect.partialBlock)
    say("zcrexp.txt", Reports.phrase.deflected :: Reports.Phrase, Reports.column.text :: Reports.Column, {tostring(share), tostring(chance)})
    r.amount = Lines.truncate(r.amount * (100 - math.min(100, share)) / 100)
end

return table.freeze({
    auras = auras, begin = begin, round = round, gather = gather, release = release,
    before = before, after = after, block = block, promoted = promoted,
})
