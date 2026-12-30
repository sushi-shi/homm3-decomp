--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local N = require("../api/numbers")
local T = require("../api/text")
local W = require("../api/world")
local State = require("../api/state")
local Rates = require("./drill_rates")
local Ranks = require("./stack_ranks")
local Talents = require("./talent_actions")
local Training = require("./troop_training")
local game, unit = W.game, C.creature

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
        and (battle:human(C.side.attacker) or battle:human(C.side.defender)))
end

-- A soldier who was brought back pays only once.
local function loss(e: E.TroopsLost, _: E.TroopsLostResult)
    local victim, battle = e.stack, e.battle
    if not measuring:on(battle) or victim.slot == C.row.none then return end
    local source = e.source or battle.active
    if not source or source.slot == C.row.none or source.side == victim.side or source.control == victim.control then return end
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
    local f, creature = Ranks.of(stack), game:creature(stack.creature)
    if f.rank < Training.grade.basic or not creature or stack.count < 1 then return end
    local origin = game:creature(f.origin)
    local plan = Training.schedule(stack.creature, creature.tier - 1, if origin and f.origin ~= stack.creature then origin.tier - 1 else nil)
    local known = Ranks.points:get(stack)
    if known >= plan.most then return end
    local dragon = game:creature(unit.bloodDragon)
    local tier = if dragon and dragon.fightValue > 0 and creature.fightValue >= dragon.fightValue then 8
        else Training.tierOf(creature.tier - 1)
    local rates = Rates.current()
    local percent = if battle:human(stack.side) then rates.human elseif battle:hero(stack.side) then rates.army else rates.garrison
    local rate = G.measure("reward", percent * plan.share, {of = "battle_training", rank = tier, high = 100000000})
    -- Tier and banner count before the gain is rounded.
    local factor = (if f.order == Training.order.training then 3 else 2) * rate
    local rest = N.divideProduct(earned % stack.count, factor, stack.count, 0)
    local gain = (earned // stack.count * factor + rest) // (20000 * tier)
    local now = math.clamp(known + gain, 0, plan.most)
    if now <= known then return end
    Ranks.points:set(stack, now)
    local troop = stack.troop
    if troop then Training.experience:set(troop, math.min(plan.most, Training.experience:get(troop) + now - known)) end
    local rank = Training.rankAt(plan, now)
    if rank <= f.rank then return end
    if over then
        Ranks.ranks:set(stack, rank + 1)
        return
    end
    local before = Ranks.raise(stack, rank)
    if not before then return end
    Talents.promoted(battle, stack, before)
    if battle.quick then return end
    W.ui:log(T.stack_experience.promoted())
    W.ui:sound("GOODLUCK.82M")
    stack:play("Chevron.def")
end

local function settle(battle: W.Battle, over: boolean)
    if not measuring:on(battle) then return end
    measuring:mark(battle, false)
    for side = C.side.attacker, C.side.defender do
        for _, stack in ipairs(battle:stacks(side)) do
            if merit:on(stack) then award(battle, stack, over) end
        end
    end
end

local function acted(e: E.Ordered, _: E.OrderedResult) settle(e.battle, false) end
local function ended(e: E.BattleEnded, _: E.BattleEndedResult) settle(e.battle, true) end

return table.freeze({begin = begin, loss = loss, acted = acted, ended = ended})
