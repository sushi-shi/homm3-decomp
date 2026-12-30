--!strict
local E = require("../api/events")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")
local Preferences = require("./preferences")

local function orderButtons(_: E.ScreenOpened, _r: E.ScreenOpenedResult)
    local ui, text = W.ui, T.group_orders
    ui:shortcut("wait_all", C.key.w)
    ui:shortcut("defend_all", C.key.d)
    ui:shortcut("defend_all", C.key.space)
    local wait = ui:button("wait_all", "b_allwait.def", 735, 6)
    if wait then wait.hint, wait.help = text.waitHint(), text.waitHint() end
    local defend = ui:button("defend_all", "b_allwait.def", 782, 6)
    if defend then defend.hint, defend.help = text.defendHint(), text.defendHint() end
end

-- The order that goes on for the next stacks of the same side in this round.
export type Order = number
local order = table.freeze({none = 0, wait = 1, defend = 2})
local standing, side, round = State.battle("orders.kind") :: State.Saved<W.Battle, Order>,
    State.battle("orders.side") :: State.Saved<W.Battle, C.Side>, State.battle("orders.round")

-- An exempt troop takes its own turn.
local function exempt(stack: W.Stack, wait: boolean): boolean
    return stack.creature == C.creature.arrowTower or (wait and stack:is(C.trait.waiting))
        or (stack:is(C.trait.siegeWeapon) and Preferences.on("skipSiege"))
end

local function obey(stack: W.Stack, wait: boolean): boolean
    return if wait then stack:wait() else stack:defend()
end

local function issueOrders(e: E.Clicked, r: E.ClickedResult)
    local battle, wait = W.game.battle, e.button == "wait_all"
    if not battle or (not wait and e.button ~= "defend_all") then return end
    r.handled = true
    local stack = battle.active
    if not stack or not stack.awaits or (wait and battle.late) or exempt(stack, wait) then return end
    if ((battle:human(C.side.attacker) and battle:human(C.side.defender)) or Preferences.on("confirmOrders"))
        and not W.ui:ask(if wait then T.group_orders.waitAll() else T.group_orders.defendAll()) then return end
    if not obey(stack, wait) then return end
    standing:set(battle, if wait then order.wait else order.defend)
    side:set(battle, battle.control)
    round:set(battle, battle.round)
end

-- A change of controller or a new round ends the queue.
local function nextOrder(e: E.StackTurn, _r: E.StackTurnResult)
    local battle, stack = e.battle, e.stack
    local kind = standing:get(battle)
    if kind == order.none then return end
    if battle.control ~= side:get(battle) or battle.round ~= round:get(battle) or not stack.awaits
        or (kind == order.wait and battle.late) then
        standing:set(battle, order.none)
    elseif not exempt(stack, kind == order.wait) and not obey(stack, kind == order.wait) then
        standing:set(battle, order.none)
    end
end

local male = {
    "CH00", "CH01b", "CH02", "CH03b", "CH04b", "CH05", "CH06", "CH07b", "CH08",
    "CH09b", "CH010", "CH011b", "CH013", "CH013b", "CH014", "CH015", "CH16", "CH17",
}
local female = {
    "CH00b", "CH01", "CH02b", "CH03", "CH04", "CH05b", "CH06b", "CH07", "CH08b",
    "CH09", "CH010b", "CH11", "CH012", "CH012b", "CH014", "CH015", "CH16b", "CH17b",
}

local function portraits(_: E.Configuring, _r: E.ConfiguringResult)
    local rules = W.game.rules
    for i, name in ipairs(male) do rules:general(i - 1, false, name .. ".def") end
    for i, name in ipairs(female) do rules:general(i - 1, true, name .. ".def") end
end

return table.freeze({
    order = order, orderButtons = orderButtons,
    issueOrders = issueOrders, nextOrder = nextOrder, portraits = portraits,
})
