--!strict
local E = require("../api/events")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local controls = require("./enhancement_controls")

local function spellBar(e: E.ScreenControls, r: E.ScreenControlsResult)
    if e.screen == "battleMargin" and e.width >= 60 and e.height >= 600 then r.spellBar = true end
end

local function markedSpell(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.screen ~= "battleMargin" or e.role ~= "markedSpell" or not e.localSide or e.slot < 0 or e.slot >= 10 then return end
    if e.device == "keyboard" and e.down and e.key == "digit" and e.digit == (e.slot + 1) % 10
        and e.spell >= 0 and not e.tactics and (not e.cast or e.unlimited) then
        r.action = "cast"
    elseif e.device == "right" and e.down and e.spell >= 0 then
        r.action = "inspect"
    elseif e.device == "left" and not e.down then
        r.action = if e.ctrl then "clear" else "assign"
    end
end

local function spellHint(e: E.ScreenHint, r: E.ScreenHintResult)
    if e.kind == "markedSpell" and e.screen == "battleMargin" and e.slot >= 0 and e.slot < 10 then
        r.message = "{" .. tostring((e.slot + 1) % 10) .. "} " .. e.name
    end
end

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
        or (e.siege and controls.enabled(e.options, controls.flags.skipSiege)) then
        r.order = if e.begin then "cancel" else "skip"
        return
    end
    r.order = "issue"
    if e.begin and (e.versus or controls.enabled(e.options, controls.flags.confirmOrders)) then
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
    spellBar = spellBar, markedSpell = markedSpell, spellHint = spellHint, orderButtons = orderButtons,
    issueOrders = issueOrders, groupOrder = groupOrder, portraits = portraits,
})
