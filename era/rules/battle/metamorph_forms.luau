--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Combat = require("../api/combat")
local N = require("../api/numbers")
local State = require("../api/state")
local W = require("../api/world")
local original = C.creature.earthMessenger

-- What came with the army, and what its shapes have lost since, in health.
local home = State.stack("metamorphs.home")
local lost = State.stack("metamorphs.lost")

local function gather(e: E.BattleSetup, _: E.BattleSetupResult)
    for side = 0, 1 do
        for _, stack in ipairs(e.battle:stacks(side)) do
            if stack.creature == original and stack.slot >= 0 then home:set(stack, stack.initial) end
        end
    end
end

-- A new shape cannot gain health. It rounds down for free.
local function bodies(stack: W.Stack, from: W.Creature, to: W.Creature): number
    if to.id == from.id or to.id == original or not Combat.soldier(to.id)
        or to.bandHigh < 1 or to.health < 1 or not stack:fits(to.id) then return 0 end
    local wound = stack.wound * from.health // stack.health
    local count = N.divideProduct(stack.count, from.health, to.health, -wound)
    return if count > N.maximum or count < 1 then 0 else count
end

local function assume(battle: W.Battle, stack: W.Stack, from: W.Creature, to: W.Creature)
    local count, before = bodies(stack, from, to), stack.count
    if count == 0 then return end
    local fallen = math.max(0, stack.initial - before) * from.health
    if not stack:become(to.id, count) then return end
    local body = W.game:creature(original)
    if fallen > 0 and body then
        lost:set(stack, math.min(lost:get(stack) + fallen, home:get(stack) * body.health, N.maximum))
    end
    local form = if count == 1 then G.name("unit", to.id) else G.name("units", to.id)
    battle:log(if before == 1 then T.metamorphs.singleChange({form = form})
        else T.metamorphs.groupChange({form = form}))
end

-- Only its own body can change, not a copy or one with borrowed creatures.
local function free(stack: W.Stack): W.Creature?
    if not home:on(stack) or not stack.alive or stack.slot < 0 or stack.borrowed > 0 then return nil end
    return W.game:creature(stack.creature)
end

local function open(e: E.StackTurn, _: E.StackTurnResult)
    local stack = e.stack
    if stack.creature ~= original then return end
    local from = free(stack)
    if not from then return end
    local available: {W.Creature} = {}
    local limit = G.measure("limit", 7, {high = 7})
    for id = 0, C.creature.dracolich do
        local to = W.game:creature(id)
        if to and to.tier > 1 and to.tier <= limit and to.fightValue > 0 and bodies(stack, from, to) > 0 then
            table.insert(available, to)
        end
    end
    if #available > 0 then
        assume(e.battle, stack, from, available[1 + G.roll(0, #available - 1)])
    end
end

-- It takes the form of whom it kills in its own turn.
local function devour(e: E.Attacked, _: E.AttackedResult)
    local stack, victim = e.source, e.target
    if victim.alive or e.battle.active ~= stack or stack.side == victim.side
        or victim:is(C.trait.clone) or victim:is(C.trait.summoned) then return end
    local from, to = free(stack), W.game:creature(victim.creature)
    if from and to then assume(e.battle, stack, from, to) end
end

-- Losses return as Metamorphs before the game counts casualties. All of
-- them are rounded up once, together.
local function restore(e: E.BattleEnded, _: E.BattleEndedResult)
    local body = W.game:creature(original)
    if not body then return end
    for side = 0, 1 do
        for _, stack in ipairs(e.battle:stacks(side)) do
            local initial = home:get(stack)
            if initial == 0 then continue end
            local borrowed = math.min(stack.count, stack.borrowed)
            local count = stack.count - borrowed
            stack.borrowed = 0
            local form = W.game:creature(stack.creature)
            if count > 0 and form then
                local earlier, hp = lost:get(stack), body.health
                local fallen = math.max(0, stack.initial - count)
                local losses = N.divideProduct(fallen, form.health, hp, earlier % hp + hp - 1)
                count = math.max(1, initial - earlier // hp - losses)
            end
            stack:settle(original, if count == 0 and borrowed > 0 then 1 else count, initial)
            if count == 0 and borrowed > 0 then stack.borrowed = 1 end
        end
    end
end

local function describe(e: E.Description, r: E.DescriptionResult)
    if e.id ~= original then return end
    if e.kind == "singular" then
        r.text = T.metamorphs.singular()
    elseif e.kind == "plural" then
        r.text = T.metamorphs.plural()
    elseif e.kind == "creature" then
        r.text = T.metamorphs.hint()
    end
end

local function replace(r: E.CreatureRanksResult, oldKind: number, oldDetail: number,
                       kind: number, detail: number, base: number)
    local slot = -1
    for i = 0, #r.rows - 1 do
        local row = r.rows[i]
        if row.kind == oldKind and row.detail == oldDetail then
            slot = i
            break
        end
        if row.kind == 0 and slot < 0 then slot = i end
    end
    if slot < 0 then return end
    local row = r.rows[slot]
    row.kind = kind
    row.detail = detail
    row.level[0] = 0
    for rank = 1, #row.level - 1 do
        row.level[rank] = G.measure("power", base, {rank = rank, high = 255})
    end
end

local function abilities(e: E.CreatureRanks, r: E.CreatureRanksResult)
    if e.unit ~= original or e.basic then return end
    replace(r, string.byte("a"), 10, string.byte("W"), string.byte("+"), 0)
    replace(r, string.byte("p"), 67, string.byte("r"), 75, 30)
end

return table.freeze({gather = gather, open = open, devour = devour, restore = restore, describe = describe, abilities = abilities})
