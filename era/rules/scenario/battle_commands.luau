--!strict
local E = require("../api/events")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local controls = require("./enhancement_controls")
local Preferences = require("./preferences")

local function orderButtons(e: E.ScreenControls, r: E.ScreenControlsResult)
    if e.screen ~= "battle" then return end
    controls.imageButton(e, r, "wait_all", "b_allwait.def", T.group_orders.waitHint(), 735, 6, 12, 12)
    controls.imageButton(e, r, "defend_all", "b_allwait.def", T.group_orders.defendHint(), 782, 6, 12, 12)
end

local function issueOrders(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.screen ~= "battle" or not e.localSide then return end
    local key = e.device == "keyboard" and e.down and e.alt
    if controls.pressed(e, "wait_all") or (key and e.key == "W") then
        r.order = "wait"
    elseif controls.pressed(e, "defend_all") or (key and (e.key == "D" or e.key == "space")) then
        r.order = "defend"
    else
        return
    end
    r.action = "order"
end

local function groupOrder(e: E.GroupOrder, r: E.GroupOrderResult)
    local wait = e.command == "wait"
    -- A change of controller ends the queue. An exempt troop takes its own turn.
    if e.opposing or not e.human or not e.controlled or (wait and e.phase) then return end
    if e.unit == C.creature.arrowTowers or (wait and e.waited)
        or (e.siege and Preferences.on("skipSiege")) then
        r.order = if e.begin then "cancel" else "skip"
        return
    end
    r.order = "issue"
    if e.begin and (e.versus or Preferences.on("confirmOrders")) then
        r.question = if wait then T.group_orders.waitAll() else T.group_orders.defendAll()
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
    orderButtons = orderButtons,
    issueOrders = issueOrders, groupOrder = groupOrder, portraits = portraits,
})
