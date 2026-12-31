--!strict
local E = require("../api/events")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local Preferences = require("./preferences")
local Banners = require("../battle/army_banners")

local entrance, exit, twoWay = C.object.oneWayEntrance, C.object.oneWayExit, C.object.twoWayMonolith

-- Ctrl with a right click on a monolith lists where it leads. From an exit
-- the list shows the ways in, which nobody can travel backwards.
local function portals(e: E.Clicked, r: E.ClickedResult)
    local game, ui, player, portal = W.game, W.ui, e.player, e.object
    if not e.ctrl or not player or not portal then return end
    local kind = portal.kind
    if kind ~= entrance and kind ~= exit and kind ~= twoWay then return end
    local incoming = kind == exit
    local target = if kind == entrance then exit elseif incoming then entrance else twoWay
    local places: {W.Square}, rows: {string} = {}, {}
    local text = T.portal_routes
    for _, other in ipairs(game:objects(target)) do
        local square = other.entrance
        if other.subtype ~= portal.subtype or not square or square == portal.entrance or not player:sees(square) then continue end
        -- A way out that a hero of the own team blocks is no way out.
        local top = square.object
        local hero = top and top.hero
        local owner = hero and hero.owner
        if not incoming and owner and player:allied(owner) then continue end
        local at = {x = square.x, y = square.y}
        table.insert(places, square)
        table.insert(rows, if square.z == C.layer.surface then text.surface(at) else text.underground(at))
    end
    r.handled = true
    if #places == 0 then
        ui:popup(if incoming then text.noEntrances() else text.noExits())
        return
    end
    local row = ui:pick(if incoming then text.incoming() else text.outgoing(), rows)
    if row then ui:look(places[row], 0) end
end

local function loadKey(e: E.KeyPressed, r: E.KeyPressedResult)
    if e.ctrl then r.handled = W.ui:open("load") end
end

-- Alt with a right click on the map shows the selected hero, or how far a
-- square is. Shift with a click on another hero selects that hero, and
-- with Alt as well sends the hero away.
local function mapClick(e: E.Clicked, r: E.ClickedResult)
    local ui, hero, player = W.ui, e.hero, e.player
    local square = e.square
    if e.ctrl or not player or not square then return end
    local thing = square.object
    local target = thing and thing.hero
    if target and target.owner ~= player then target = nil end
    local text = T.quick_commands
    if e.right then
        if not e.alt or not hero then return end
        r.handled = true
        if target == hero then
            hero:show()
            return
        end
        local cost, left = hero:distance(square), hero.movement
        ui:popup(if not cost or cost <= 0 then text.unreachable({hero = hero.name})
            elseif cost > left then text.longJourney({cost = cost, hero = hero.name})
            else text.route({cost = cost, hero = hero.name, remaining = left - cost}))
    elseif e.shift and target and target ~= hero then
        r.handled = true
        if not e.alt then
            target:select()
        elseif ui:ask(text.dismiss({hero = target.name})) then
            target:dismiss()
        end
    end
end

local function heroNotes(e: E.Clicked, r: E.ClickedResult)
    if e.item ~= "backpackView" and e.item ~= "questLog" then return end
    r.handled = true
    W.ui:popup(if e.item == "questLog" then T.quick_commands.questLog() else T.quick_commands.backpack())
end

-- Another rule of the game takes a single banner with the right Control key.
local function banner(e: E.Clicked, r: E.ClickedResult)
    local hero = e.hero
    if not hero or hero.owner ~= e.player or not W.ui:pressed(C.key.control) or not Banners.take(hero, e.slot + 1) then return end
    r.handled = true
    W.ui:sound("Button.wav")
    W.ui:refresh()
end

local function general(e: E.Clicked, r: E.ClickedResult)
    local battle, hero = W.game.battle, e.hero
    if not battle or not hero then return end
    local ally = hero.owner == battle:player(battle.control)
    if Preferences.on(if ally then "ally" else "enemy") and hero:show() then r.handled = true end
end

local function ransom(_: E.Clicked, r: E.ClickedResult)
    local battle, text = W.game.battle, T.quick_commands
    local player = if battle then battle:player(battle.control) else nil
    if not battle or not player or not battle.maySurrender then return end
    local cost, available = battle.ransom, player:resource(C.resource.gold)
    r.handled = true
    W.ui:popup(if cost >= 0 then text.surrender({available = available, cost = cost})
        else text.funds({available = available}))
end

-- The box of the date tells the real time as well.
local function clock(e: E.Describing, r: E.DescribingResult)
    local ui, text = W.ui, T.quick_commands
    local time = ui.clock or ""
    r.text ..= "\n\n" .. (if ui.battery >= 0 then text.clockAndBattery({battery = ui.battery, time = time})
        else text.clock({time = time}))
end

return table.freeze({
    portals = portals, loadKey = loadKey, mapClick = mapClick, heroNotes = heroNotes,
    banner = banner, general = general, ransom = ransom, clock = clock,
})
