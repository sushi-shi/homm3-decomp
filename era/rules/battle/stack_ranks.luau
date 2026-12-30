--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local W = require("../api/world")
local State = require("../api/state")
local Lines = require("./rank_lines")
local Training = require("./troop_training")
local Guards = require("../world/guard_ranks")
local Laws = require("../world/laws")
local game, unit, trait = W.game, C.creature, C.trait

-- What troops can do in a battle thanks to their experience.
--
--     the army place --points, banner--> a fighter --rank--> its lines
--                                            |
--                     numbers of the stack, traits, spells and summons

-- Other rules and the window of a stack read these. A stack without an army
-- place, such as a Henchman, brings its own through `join`.
local points = State.stack("ranks.points")
local banner = State.stack("ranks.banner") :: State.Saved<W.Stack, Training.Order>
local shown = State.battle("ranks.shown")

export type Fighter = {
    origin: C.Creature,      -- the one that came with the army
    lines: Lines.Lines,
    rank: Training.Grade,    -- none when nobody has ranks in this battle
    order: Training.Order,   -- of the Warlord's Banners
}
-- What a stack was when it was formed. A creature and a rank count from 1
-- here, so that 0 stands for a stack without them.
local origins = State.stack("ranks.origin") :: State.Saved<W.Stack, C.Saved>
local ranks = State.stack("ranks.rank") :: State.Saved<W.Stack, C.Saved>
local gifts = State.stack("ranks.gifts") :: State.Saved<W.Stack, C.Saved>
local counted = State.stack("ranks.counted")
-- The numbers of a stack without its rank, and what the rank adds now.
local function numberOf(part: "base" | "gain", what: Lines.Figure): State.Saved<W.Stack, C.Amount>
    return State.stack("ranks." .. part .. "." .. tostring(what))
end

-- The order of the numbers in `base` and `gain`.
local figure = Lines.figure
local hp, attack, defense, low, high, speed, shots, casts, replies =
    figure.health, figure.attack, figure.defense, figure.minDamage, figure.maxDamage, figure.speed, figure.shots, figure.casts,
    figure.replies

local persistent = {"stack_experience", "battle_training", "basic_ranks", "elite_training", "banner_orders", "army_training"}
local function lasting(): boolean
    for _, feature in ipairs(persistent) do
        if G.enabled(feature) then return true end
    end
    return false
end

local function officer(creature: C.Creature): boolean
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

local kinds: {[string]: Lines.Figure} = {H = hp, A = attack, D = defense, m = low, M = high, S = speed, O = shots, P = casts, R = replies}

-- The whole bonus over the numbers without a rank. A banner adds its flat
-- part and doubles the line of the same number.
local function bonuses(f: Fighter, stack: W.Stack, base: {number}): {number}
    local out = table.create(9, 0)
    if stack.slot == C.row.none and (stack.creature == unit.arrowTower or officer(stack.creature)) then return out end
    local flat: {C.Amount} = table.create(9, 0)
    if f.order == Training.order.health then flat[hp] = 2
    elseif f.order == Training.order.attack then flat[attack] = 2
    elseif f.order == Training.order.defense then flat[defense] = 2
    elseif f.order == Training.order.damage then flat[low], flat[high] = 1, 1
    elseif f.order == Training.order.speed then flat[speed] = 1 end
    for i, amount in ipairs(flat) do out[i] = amount end
    if Lines.present() then
        local creature = game:creature(f.origin)
        local disarmed = creature ~= nil and Laws.disarmed:on(creature)
        for _, line in ipairs(f.lines) do
            local what = kinds[line.kind]
            if not what or (what == shots and disarmed) then continue end
            local from = if what == replies then 1 else base[what]
            out[what] = increase(from, string.char(line.detail), Lines.at(line, f.rank), flat[what])
        end
    else
        local creature = game:creature(f.origin)
        local best = maxima[Training.tierOf(if creature then creature.tier - 1 else 0)]
        out[hp] = increase(base[hp], "%", f.rank * 5, flat[hp])
        out[attack] = increase(0, "+", f.rank * best[1] // 10, flat[attack])
        out[defense] = increase(0, "+", f.rank * best[2] // 10, flat[defense])
        out[high] = increase(0, "+", f.rank * best[3] // 10, flat[high])
        out[low] = increase(0, "+", f.rank * best[4] // 10, flat[low])
    end
    if f.order == Training.order.response then out[replies] += 2 end
    return out
end

-- Letters of the kind f and the trait that each of them grants.
local letters: {[string]: number} = {
    F = trait.flyingArmy, S = trait.shootingArmy, B = trait.hasExtendedAttack, L = trait.alive, ["1"] = trait.king1, ["2"] = trait.king2,
    ["3"] = trait.king3, P = trait.immuneToMindSpells, E = trait.noMeleePenalty, I = trait.immuneToFireSpells, D = trait.twoAttacks,
    R = trait.freeAttack, M = trait.noMorale, U = trait.undead, A = trait.multiHeaded, G = trait.dragon,
}

-- One in a line gives an ability, two leaves it and anything else takes it
-- away, unless the repairs of the Enhancement Mod keep what a creature has.
local function abilities(f: Fighter, stack: W.Stack, previous: Training.Grade)
    local creature = game:creature(f.origin)
    local disarmed = creature ~= nil and Laws.disarmed:on(creature)
    for _, line in ipairs(f.lines) do
        local letter = if line.kind == "f" then string.char(line.detail) else ""
        local granted = letters[letter]
        if not granted or (disarmed and (letter == "S" or letter == "E")) then continue end
        local now: Lines.Grant = Lines.at(line, f.rank)
        if previous >= Training.grade.basic and Lines.at(line, previous) == now then continue end
        if now == Lines.grant.yes then
            stack:mark(granted, true)
        elseif now ~= Lines.grant.unset and not game.rules.engineRepairs then
            stack:mark(granted, false)
        end
    end
end

-- Spent shots, spells and replies and the changes of other rules belong to
-- the battle. Only the difference to the last rank is applied.
local function count(f: Fighter, stack: W.Stack, previous: Training.Grade)
    local base, was = table.create(9, 0), table.create(9, 0)
    for what: Lines.Figure = figure.health, figure.replies do
        base[what] = numberOf("base", what):get(stack)
        was[what] = numberOf("gain", what):get(stack)
    end
    local now = bonuses(f, stack, base)
    local function change(what: Lines.Figure): number return now[what] - was[what] end
    if change(hp) ~= 0 then stack.health = math.max(1, stack.health + change(hp)) end
    if change(attack) ~= 0 then stack.attack = math.max(0, stack.attack + change(attack)) end
    if change(defense) ~= 0 then stack.defense = math.max(0, stack.defense + change(defense)) end
    if change(high) ~= 0 then stack.maxDamage = math.max(0, stack.maxDamage + change(high)) end
    if change(low) ~= 0 then stack.minDamage = math.max(0, stack.minDamage + change(low)) end
    if change(speed) ~= 0 then stack.speed = math.max(0, stack.speed + change(speed)) end
    if change(shots) ~= 0 then stack.shots = math.max(0, stack.shots + change(shots)) end
    if change(casts) ~= 0 then stack.casts = math.max(0, stack.casts + change(casts)) end
    -- answers() counts these from the next round on.
    if counted:on(stack) and change(replies) ~= 0 then stack.replies = math.max(0, stack.replies + change(replies)) end
    for what: Lines.Figure = figure.health, figure.replies do
        if change(what) ~= 0 then numberOf("gain", what):set(stack, now[what]) end
    end
    counted:mark(stack, true)
    abilities(f, stack, previous)
end

-- A stack with a new shape starts with the numbers of that shape.
local function measure(stack: W.Stack)
    local base: {C.Amount} =
        {stack.health, stack.attack, stack.defense, stack.minDamage, stack.maxDamage, stack.speed, stack.shots, stack.casts, C.saved.none}
    for what, value in ipairs(base) do
        numberOf("base", what):set(stack, value)
        numberOf("gain", what):set(stack, C.saved.none)
    end
    counted:mark(stack, false)
end

-- ------------------------------------------- the stacks of a battle

local function rankOf(creature: C.Creature, xp: number): Training.Grade
    local kind = game:creature(creature)
    if not kind then return Training.grade.basic end
    return Training.rankAt(Training.schedule(creature, kind.tier - 1), xp)
end

-- The abilities that guards draw for one battle stand behind their own.
local function linesFor(origin: C.Creature, code: C.Saved): Lines.Lines
    local own = Lines.of(origin)
    if code == C.saved.none then return own end
    local all = table.clone(own)
    for _, line in ipairs(Guards.linesOf(code)) do
        if #all < Lines.most then table.insert(all, line) end
    end
    return all
end

-- A stack that was formed in this battle, also one without a rank.
local function known(stack: W.Stack): Fighter?
    local origin = origins:get(stack) - 1
    if origin < unit.first then return nil end
    return {
        origin = origin, lines = linesFor(origin, gifts:get(stack)),
        rank = ranks:get(stack) - 1, order = banner:get(stack),
    }
end

-- A computer hero hands no banners out on the map. Those in the pack go with
-- the best troops, one for each stack, for the length of a battle and with an
-- order that is drawn. ParseAIExpErt and StartAllBF of WoG, crexpo.cpp 4934.
local function worth(troop: W.Troop): C.Amount
    local kind = game:creature(troop.creature)
    if not kind or troop.count <= 0 then return 0 end
    local steps = rankOf(troop.creature, Training.experience:get(troop)) + 1
    return kind.tier ^ 3 * steps ^ 2 * troop.count
end

local function handed(stack: W.Stack, troop: W.Troop): Training.Order?
    local hero = troop.hero
    local owner = if hero then hero.owner else nil
    if not hero or not owner or owner.human then return nil end
    local left, own = hero:packed(C.item.warlordsBanner), worth(troop)
    if left == 0 or own == 0 then return nil end
    for _, other in ipairs(hero.army.troops) do
        local value = worth(other)
        if value > own or value == own and other.slot < troop.slot then left -= 1 end
    end
    if left <= 0 then return nil end
    -- The first five orders for a defender. An attacker can draw those after the
    -- one of training as well.
    local drawn: C.Amount = G.roll(1, if stack.side == C.side.attacker then 8 else 5)
    return if drawn > 5 then drawn + 1 else drawn
end

local function enlist(battle: W.Battle, stack: W.Stack, joins: boolean)
    local origin = stack.creature
    measure(stack)
    origins:set(stack, origin + 1)
    ranks:set(stack, C.saved.none)
    gifts:set(stack, C.saved.none)
    if officer(origin) then return end
    local rank: Training.Grade = Training.grade.none
    if lasting() or Guards.temporary(battle) then
        local troop = stack.troop
        if troop then
            points:set(stack, Training.experience:get(troop))
            banner:set(stack, handed(stack, troop) or Training.banner:get(troop))
        end
        shown:mark(battle, true)
        -- A lent rank comes with the experience that belongs to it.
        local kind, lent = game:creature(origin), Guards.rank(battle, stack)
        if kind and lent > rankOf(origin, points:get(stack)) then
            points:set(stack, Training.pointsFor(Training.schedule(origin, kind.tier - 1), lent))
        end
        rank = math.max(rankOf(origin, points:get(stack)), lent)
    end
    gifts:set(stack, Guards.gifts(stack))
    if rank < Training.grade.basic and gifts:on(stack) then rank = Training.grade.basic end
    ranks:set(stack, rank + 1)
    -- Whoever joins later fights as he is, unless he guards something.
    local f = known(stack)
    if f and rank >= Training.grade.basic and (not joins or rank > Training.grade.basic) then count(f, stack, Training.grade.none) end
end

local function formed(e: E.StackFormed, _: E.StackFormedResult)
    local stack = e.stack
    local f = if e.again then known(stack) else nil
    if not f then
        enlist(e.battle, stack, false)
        return
    end
    -- A new shape has its own numbers and keeps the rank and the lines of
    -- the creature that came with the army.
    measure(stack)
    if f.rank >= Training.grade.basic then count(f, stack, Training.grade.none) end
end

local function entered(e: E.StackEntered, _: E.StackEnteredResult)
    enlist(e.battle, e.stack, true)
end

-- A stack that comes from no place of an army brings its points and the order
-- of its banner itself, once it has all its other numbers.
local function join(stack: W.Stack, xp: number, order: Training.Order)
    points:set(stack, xp)
    banner:set(stack, order)
    enlist(assert(game.battle), stack, false)
    -- The game has counted out how often it strikes back in the first round.
    local more = numberOf("gain", replies):get(stack)
    if more ~= 0 then stack.replies = math.max(0, stack.replies + more) end
end

-- The lines of a stack, its rank and the order of its banner. No lines and
-- no rank when it has none in this battle.
local none: Fighter = {origin = unit.none, lines = {}, rank = Training.grade.none, order = Training.order.none}
local function of(stack: W.Stack): Fighter
    return if ranks:on(stack) then known(stack) or none else none
end

-- How often a stack strikes back in a round.
local function answers(e: E.StackNumber, r: E.StackNumberResult)
    r.value = math.max(0, r.value + numberOf("gain", replies):get(e.stack))
end

-- ----------------------------------------------------------- promotions

-- Give a stack a higher rank. The rank it had, or nothing if this is none.
-- battle_lessons.luau adds what a promotion brings besides numbers.
local function raise(stack: W.Stack, rank: Training.Grade): Training.Grade?
    local f = of(stack)
    if f.rank < Training.grade.basic or rank <= f.rank then return nil end
    local before = f.rank
    f.rank = rank
    ranks:set(stack, rank + 1)
    count(f, stack, before)
    return before
end

return table.freeze({
    formed = formed, entered = entered, join = join, answers = answers, of = of, rankOf = rankOf, raise = raise,
    lasting = lasting, officer = officer, points = points, ranks = ranks,
})
