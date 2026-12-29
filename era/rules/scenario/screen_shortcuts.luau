--!strict
local E = require("../api/events")
local T = require("../api/text")
local controls = require("./enhancement_controls")

local function portals(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.screen == "adventure" and e.role == "map" and e.ctrl and e.device == "right" and e.down then
        r.action = "panel"
        r.panel = "portals"
    end
end

local function routes(e: E.AdventureLook, r: E.AdventureLookResult)
    if e.phase ~= "routes" then return end
    local page = e.routes
    local text = T.portal_routes
    if page.total == 0 then
        r.text = if page.incoming then text.noEntrances() else text.noExits()
        return
    end
    r.caption = if page.incoming then text.incoming() else text.outgoing()
    for i = 0, page.count - 1 do
        local p = page.places[i]
        r.destinations[i] = if p.z == 0 then text.surface({x = p.x, y = p.y})
            else text.underground({x = p.x, y = p.y})
    end
    if page.first > 0 then r.previous = text.previous() end
    if page.first + page.count < page.total then r.next = text.nextPage() end
end

local function mapKey(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.device == "keyboard" and e.ctrl and e.key == "L" then
        r.action = "load"
    elseif e.role == "map" and not e.ctrl and e.device == "right" and e.alt and e.hero >= 0 then
        if e.mapHero == e.hero then
            r.action = "inspect"
        else
            r.action = "navigate"
            r.move = "route"
        end
    elseif e.role == "map" and e.device == "left" and e.shift and not e.ctrl and e.mapHero >= 0 and e.mapHero ~= e.hero then
        if not e.alt then
            r.action = "navigate"
            r.move = "selectHero"
        elseif e.step == 0 then
            r.action = "prompt"
            r.prompt.kind = "question"
            r.prompt.text = T.quick_commands.dismiss({hero = e.mapName})
        elseif e.reply == 1 then
            r.action = "navigate"
            r.move = "dismissHero"
        else
            r.action = "consume"
        end
    end
end

local function shortcuts(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if not e.down then return end
    if e.screen == "adventure" then
        mapKey(e, r)
    elseif e.device == "right" and e.screen == "hero" then
        if e.leftCtrl and e.role == "army" then
            r.action = "banner"
        elseif e.role == "backpackView" or e.role == "questLog" then
            r.action = "notice"
            r.popup = true
            r.notice = if e.role == "questLog" then T.quick_commands.questLog() else T.quick_commands.backpack()
        end
    elseif e.device == "right" and e.screen == "battle" then
        local flag = if e.friendly then controls.flags.ally else controls.flags.enemy
        if e.role == "general" and controls.enabled(e.enhancements, flag) then
            r.action = "inspect"
        elseif e.role == "surrender" and e.localSide then
            r.action = "surrender"
        end
    end
end

local function digits(value: number): string
    return if value < 10 then "0" .. tostring(value) else tostring(value)
end

local function estimates(e: E.ScreenHint, r: E.ScreenHintResult)
    local text = T.quick_commands
    if e.kind == "route" then
        if e.cost <= 0 then
            r.message = text.unreachable({hero = e.name})
        elseif e.cost > e.available then
            r.message = text.longJourney({cost = e.cost, hero = e.name})
        else
            r.message = text.route({cost = e.cost, hero = e.name, remaining = e.available - e.cost})
        end
    elseif e.kind == "surrender" then
        r.message = if e.cost >= 0 then text.surrender({available = e.available, cost = e.cost})
            else text.funds({available = e.available})
    elseif e.kind == "date" then
        local time = digits(e.hour) .. ":" .. digits(e.minute) .. ":" .. digits(e.second)
        r.message = if e.battery >= 0 then text.clockAndBattery({battery = e.battery, time = time})
            else text.clock({time = time})
    end
end

return table.freeze({portals = portals, routes = routes, shortcuts = shortcuts, estimates = estimates})
