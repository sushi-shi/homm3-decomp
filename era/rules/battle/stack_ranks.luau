--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local N = require("../api/numbers")
local T = require("../api/text")
local W = require("../api/world")
local State = require("../api/state")
local Lines = require("./rank_lines")
local Training = require("./troop_training")
local Rates = require("./drill_rates")
local Guards = require("../world/guard_ranks")
local Laws = require("../world/laws")
local game, unit, trait = W.game, C.creature, C.trait

-- What troops can do in a battle thanks to their experience.
--
--     the army place --points, banner--> a fighter --rank--> its lines
--                                            |
--                     numbers of the stack, traits, spells and summons

-- Other rules and the window of a stack read these. A stack without an army
-- place, such as a Henchman, brings its points and its banner in them.
local points = State.stack("ranks.points")
local banner = State.stack("ranks.banner")
local shown = State.battle("ranks.shown")

export type Fighter = {
    id: number,
    origin: number,      -- the creature that came with the army
    lines: Lines.Lines,
    rank: number,        -- 0 to 10, -1 when nobody has ranks in this battle
    order: number,       -- of the Warlord's Banners from 1, 0 without one
    base: {number},      -- the numbers of the stack without its rank
    gain: {number},      -- what the rank adds now
    counted: boolean,    -- the numbers were changed at least once
}
-- Every stack of the running battle. A stack gets a new entry when it is
-- formed, and no two stacks of a battle have the same number.
local fighters: {[number]: Fighter} = {}

-- The order of the numbers in `base` and `gain`.
local hp, attack, defense, low, high, speed, shots, casts, replies = 1, 2, 3, 4, 5, 6, 7, 8, 9

local persistent = {"stack_experience", "battle_training", "basic_ranks", "elite_training", "banner_orders", "army_training"}
local function lasting(): boolean
    for _, feature in ipairs(persistent) do
        if G.enabled(feature) then return true end
    end
    return false
end

local function officer(creature: number): boolean
    return creature >= unit.paladinA and creature <= unit.astralSpiritD
end

-- ------------------------------------------------------------- bonuses

local function increase(base: number, sign: string, amount: number, flat: number): number
    local multiplier = if flat ~= 0 then 2 else 1
    local gain = 0
    if sign == "+" then
        gain = amount * multiplier
    elseif sign == "-" then
        gain = -amount * multiplier
    elseif sign == "%" then
        local scaled = math.modf((base * (100 + amount * multiplier) + 50) / 100)
        gain = scaled - base
    elseif sign == "=" then
        -- An absolute target already includes the creature's original stat.
        gain = (amount - base) * multiplier
    end
    return math.clamp(gain + flat, -2147483648, 2147483647)
end

-- Attack, defense, maximum and minimum damage at rank ten, by tier.
local maxima = table.freeze({
    {3, 3, 2, 2}, {4, 4, 4, 3}, {5, 5, 5, 5}, {8, 8, 5, 4},
    {8, 8, 7, 7}, {9, 9, 9, 8}, {10, 10, 10, 10},
})

local kinds: {[string]: number} = {H = hp, A = attack, D = defense, m = low, M = high, S = speed, O = shots, P = casts, R = replies}

-- The whole bonus over the numbers without a rank. A banner adds its flat
-- part and doubles the line of the same number.
local function bonuses(f: Fighter, stack: W.Stack): {number}
    local out = table.create(9, 0)
    if stack.slot == 0 and (stack.creature == unit.arrowTowers or officer(stack.creature)) then return out end
    local flat = table.create(9, 0)
    if f.order == 1 then flat[hp] = 2
    elseif f.order == 2 then flat[attack] = 2
    elseif f.order == 3 then flat[defense] = 2
    elseif f.order == 4 then flat[low], flat[high] = 1, 1
    elseif f.order == 5 then flat[speed] = 1 end
    for i, amount in ipairs(flat) do out[i] = amount end
    if Lines.present() then
        local creature = game:creature(f.origin)
        local disarmed = creature ~= nil and Laws.disarmed:on(creature)
        for _, line in ipairs(f.lines) do
            local what = kinds[line.kind]
            if not what or (what == shots and disarmed) then continue end
            local base = if what == replies then 1 else f.base[what]
            out[what] = increase(base, string.char(line.detail), Lines.at(line, f.rank), flat[what])
        end
    else
        local creature = game:creature(f.origin)
        local best = maxima[Training.tierOf(if creature then creature.tier - 1 else 0)]
        out[hp] = increase(f.base[hp], "%", f.rank * 5, flat[hp])
        out[attack] = increase(0, "+", f.rank * best[1] // 10, flat[attack])
        out[defense] = increase(0, "+", f.rank * best[2] // 10, flat[defense])
        out[high] = increase(0, "+", f.rank * best[3] // 10, flat[high])
        out[low] = increase(0, "+", f.rank * best[4] // 10, flat[low])
    end
    if f.order == 9 then out[replies] += 2 end
    return out
end

-- Letters of the kind f and the trait that each of them grants.
local letters: {[string]: number} = {
    F = trait.flying, S = trait.shooter, B = trait.breath, L = trait.living, ["1"] = trait.king1, ["2"] = trait.king2,
    ["3"] = trait.king3, P = trait.mindImmune, E = trait.noMeleePenalty, I = trait.fireImmune, D = trait.twoAttacks,
    R = trait.freeAttack, M = trait.noMorale, U = trait.undead, A = trait.manyHeads, G = trait.dragon,
}

-- One in a line gives an ability, two leaves it and anything else takes it
-- away, unless the repairs of the Enhancement Mod keep what a creature has.
local function abilities(f: Fighter, stack: W.Stack, previous: number)
    local creature = game:creature(f.origin)
    local disarmed = creature ~= nil and Laws.disarmed:on(creature)
    for _, line in ipairs(f.lines) do
        local letter = if line.kind == "f" then string.char(line.detail) else ""
        local granted = letters[letter]
        if not granted or (disarmed and (letter == "S" or letter == "E")) then continue end
        local now = Lines.at(line, f.rank)
        if previous >= 0 and Lines.at(line, previous) == now then continue end
        if now == 1 then
            stack:mark(granted, true)
        elseif now ~= 2 and not game.rules.engineRepairs then
            stack:mark(granted, false)
        end
    end
end

-- Spent shots, spells and replies and the changes of other rules belong to
-- the battle. Only the difference to the last rank is applied.
local function count(f: Fighter, stack: W.Stack, previous: number)
    local now, was = bonuses(f, stack), f.gain
    local function change(what: number): number return now[what] - was[what] end
    if change(hp) ~= 0 then stack.health = math.max(1, stack.health + change(hp)) end
    if change(attack) ~= 0 then stack.attack = math.max(0, stack.attack + change(attack)) end
    if change(defense) ~= 0 then stack.defense = math.max(0, stack.defense + change(defense)) end
    if change(high) ~= 0 then stack.maxDamage = math.max(0, stack.maxDamage + change(high)) end
    if change(low) ~= 0 then stack.minDamage = math.max(0, stack.minDamage + change(low)) end
    if change(speed) ~= 0 then stack.speed = math.max(0, stack.speed + change(speed)) end
    if change(shots) ~= 0 then stack.shots = math.max(0, stack.shots + change(shots)) end
    if change(casts) ~= 0 then stack.casts = math.max(0, stack.casts + change(casts)) end
    -- answers() counts these from the next round on.
    if f.counted and change(replies) ~= 0 then stack.replies = math.max(0, stack.replies + change(replies)) end
    f.gain = now
    f.counted = true
    abilities(f, stack, previous)
end

local function measure(stack: W.Stack): {number}
    return {stack.health, stack.attack, stack.defense, stack.minDamage, stack.maxDamage, stack.speed, stack.shots, stack.casts, 0}
end

-- ------------------------------------------------------------- fighters

local function rankOf(creature: number, xp: number): number
    local kind = game:creature(creature)
    if not kind then return 0 end
    return Training.rankAt(Training.schedule(creature, kind.tier - 1), xp)
end

-- The abilities that guards draw for one battle stand behind their own.
local function linesFor(origin: number, stack: W.Stack): Lines.Lines
    local own = Lines.of(origin)
    local extra = Guards.gifts(stack)
    if #extra == 0 then return own end
    local all = table.clone(own)
    for _, line in ipairs(extra) do
        if #all < Lines.most then table.insert(all, line) end
    end
    return all
end

local function enlist(battle: W.Battle, stack: W.Stack, joins: boolean): Fighter
    local f: Fighter = {
        id = stack.id, origin = stack.creature, lines = {}, rank = -1, order = 0,
        base = measure(stack), gain = table.create(9, 0), counted = false,
    }
    fighters[f.id] = f
    if officer(stack.creature) then return f end
    if lasting() or Guards.temporary(battle) then
        local troop = stack.troop
        if troop then
            points:set(stack, Training.experience:get(troop))
            banner:set(stack, Training.banner:get(troop))
        end
        shown:mark(battle, true)
        -- A lent rank comes with the experience that belongs to it.
        local kind, lent = game:creature(f.origin), Guards.rank(battle, stack)
        if kind and lent > rankOf(f.origin, points:get(stack)) then
            points:set(stack, Training.pointsFor(Training.schedule(f.origin, kind.tier - 1), lent))
        end
        f.rank = math.max(rankOf(f.origin, points:get(stack)), lent)
        f.order = banner:get(stack)
    end
    f.lines = linesFor(f.origin, stack)
    if f.rank < 0 and #f.lines > #Lines.of(f.origin) then f.rank = 0 end
    -- Whoever joins later fights as he is, unless he guards something.
    if f.rank >= 0 and (not joins or f.rank > 0) then count(f, stack, -1) end
    return f
end

local function formed(e: E.StackFormed, _: E.StackFormedResult)
    local stack = e.stack
    local f = if e.again then fighters[stack.id] else nil
    if not f then
        enlist(e.battle, stack, false)
        return
    end
    -- A new shape has its own numbers and keeps the rank and the lines of
    -- the creature that came with the army.
    f.base, f.gain, f.counted = measure(stack), table.create(9, 0), false
    if f.rank >= 0 then count(f, stack, -1) end
end

local function entered(e: E.StackEntered, _: E.StackEnteredResult)
    enlist(e.battle, e.stack, true)
end

-- The lines of a stack, its rank and the order of its banner. No lines and
-- a rank of -1 when it has none in this battle.
local none: Fighter = {id = 0, origin = -1, lines = {}, rank = -1, order = 0, base = {}, gain = {}, counted = false}
local function of(stack: W.Stack): Fighter
    local f = fighters[stack.id]
    return if f and f.rank >= 0 then f else none
end

-- How often a stack strikes back in a round.
local function answers(e: E.StackNumber, r: E.StackNumberResult)
    local f = of(e.stack)
    if f.gain[replies] then r.value = math.max(0, r.value + f.gain[replies]) end
end

-- ----------------------------------------------------------- promotions

local promoted: ((battle: W.Battle, stack: W.Stack, f: Fighter, before: number) -> ())? = nil
local function onPromotion(run: (battle: W.Battle, stack: W.Stack, f: Fighter, before: number) -> ())
    promoted = run
end

local function raise(battle: W.Battle, stack: W.Stack, rank: number)
    local f = fighters[stack.id]
    if not f or f.rank < 0 or rank <= f.rank then return end
    local before = f.rank
    f.rank = rank
    count(f, stack, before)
    if promoted then promoted(battle, stack, f, before) end
end

-- ---------------------------------------------------- lessons of a battle

-- With Battle Training troops learn from the enemies they kill with their
-- own orders and in answer to one. What a stack has earned so far counts
-- when the order is over.
local measuring = State.battle("ranks.measuring")
local merit = State.stack("ranks.merit")
local fewest = State.stack("ranks.fewest")

local function begin(e: E.Ordering, _: E.OrderingResult)
    local battle, stack = e.battle, e.stack
    local fights = e.order == "melee" or e.order == "shoot" or e.order == "creatureSpell"
    measuring:mark(battle, fights and G.enabled("battle_training") and not battle.placement and stack ~= nil and stack.alive
        and (battle:human(0) or battle:human(1)))
end

-- A soldier who was brought back pays only once.
local function loss(e: E.TroopsLost, _: E.TroopsLostResult)
    local victim, battle = e.stack, e.battle
    if not measuring:on(battle) or victim.slot == 0 then return end
    local source = e.source or battle.active
    if not source or source.slot == 0 or source.side == victim.side or source.control == victim.control then return end
    local left = victim.count
    local before = if fewest:on(victim) then fewest:get(victim) - 1 else left + e.count
    if left >= before then return end
    fewest:set(victim, left + 1)
    local creature = game:creature(victim.creature)
    if not creature then return end
    local value = math.max(0, creature.fightValue) * math.min(e.count, before - left)
    merit:set(source, math.min(N.maximum, merit:get(source) + value))
end

local function award(battle: W.Battle, stack: W.Stack, over: boolean)
    local earned = merit:get(stack)
    if earned == 0 then return end
    merit:set(stack, 0)
    local f, creature = fighters[stack.id], game:creature(stack.creature)
    if not f or f.rank < 0 or not creature or stack.count < 1 then return end
    local origin = game:creature(f.origin)
    local plan = Training.schedule(stack.creature, creature.tier - 1, if origin and f.origin ~= stack.creature then origin.tier - 1 else nil)
    local known = points:get(stack)
    if known >= plan.most then return end
    local dragon = game:creature(unit.bloodDragon)
    local tier = if dragon and dragon.fightValue > 0 and creature.fightValue >= dragon.fightValue then 8
        else Training.tierOf(creature.tier - 1)
    local rates = Rates.current()
    local percent = if battle:human(stack.side) then rates.human elseif battle:hero(stack.side) then rates.army else rates.garrison
    local rate = G.measure("reward", percent * plan.share, {of = "battle_training", rank = tier, high = 100000000})
    -- Tier and banner count before the gain is rounded.
    local factor = (if f.order == Training.trainingOrder then 3 else 2) * rate
    local rest = N.divideProduct(earned % stack.count, factor, stack.count, 0)
    local gain = (earned // stack.count * factor + rest) // (20000 * tier)
    local now = math.clamp(known + gain, 0, plan.most)
    if now <= known then return end
    points:set(stack, now)
    local troop = stack.troop
    if troop then Training.experience:set(troop, math.min(plan.most, Training.experience:get(troop) + now - known)) end
    local rank = Training.rankAt(plan, now)
    if rank <= f.rank then return end
    if over then
        f.rank = rank
        return
    end
    raise(battle, stack, rank)
    if battle.quick then return end
    W.ui:log(T.stack_experience.promoted())
    W.ui:sound("GOODLUCK.82M")
    stack:play("Chevron.def")
end

local function settle(battle: W.Battle, over: boolean)
    if not measuring:on(battle) then return end
    measuring:mark(battle, false)
    for side = 0, 1 do
        for _, stack in ipairs(battle:stacks(side)) do
            if merit:on(stack) then award(battle, stack, over) end
        end
    end
end

local function acted(e: E.Ordered, _: E.OrderedResult) settle(e.battle, false) end
local function ended(e: E.BattleEnded, _: E.BattleEndedResult) settle(e.battle, true) end

return table.freeze({
    formed = formed, entered = entered, answers = answers, begin = begin, loss = loss, acted = acted, ended = ended,
    of = of, rankOf = rankOf, raise = raise, onPromotion = onPromotion, lasting = lasting, officer = officer,
})
