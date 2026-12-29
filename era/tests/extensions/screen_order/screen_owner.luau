--!strict
local api = require("./api")

local function controls(e: api.ScreenControls, r: api.ScreenControlsResult)
    if e.screen == "options" then
        local row = r.items[0]
        row.name, row.caption, row.help = "entry", "Notebook", "Options help"
        r.count = 1
    elseif e.screen == "town" then
        local menu, other = r.items[0], r.items[1]
        menu.name, menu.sprite, menu.width, menu.height = "logMenu", "iOkay.def", 64, 32
        menu.needsTownMenu = true
        other.name, other.sprite, other.x, other.width, other.height = "free", "iOkay.def", 64, 64, 32
        r.count = 2
    elseif e.screen == "townMenu" and (e.city.visiting == 12 or e.city.visiting == 13) then
        local row = r.items[0]
        row.name, row.sprite, row.caption = "journal", "iOkay.def", "Town log"
        row.width, row.height = 64, 32
        r.count = 1
    elseif e.screen == "hero" and e.width ~= 700 then
        local row = r.items[0]
        row.name, row.sprite, row.key = "journal", "iOkay.def", "pageUp"
        row.x, row.y, row.width, row.height = 10, 10, 64, 32
        row.hint, row.help = "Status", "Button help"
        if e.width == 800 then row.replaces = "questLabel" end
        r.count = 1
    end
end

local function hint(e: api.ScreenHint, r: api.ScreenHintResult)
    if e.kind == "status" and e.button == "journal" then
        r.message, r.suffix = "Journal", " [owner]"
    elseif e.kind == "help" then
        r.suffix = " [owner]"
    end
end

local function command(e: api.ScreenCommand, r: api.ScreenCommandResult)
    if e.screen == "hall" or e.screen == "kingdom" or e.screen == "recruit" then
        if e.device == "keyboard" and e.down and e.key == "F5" and e.shift then
            r.action, r.notice = "notice", "Shortcut in " .. e.screen
        end
    elseif e.role == "button" and e.device == "left" and not e.down then
        r.action, r.notice = "notice", "Owner " .. e.button
    elseif e.role == "kingdom" then
        if e.step == 0 then
            r.action, r.prompt.kind, r.prompt.text = "prompt", "question", "Report?"
        elseif e.reply == 1 then
            r.action, r.notice = "notice", "Owner reply"
        else
            r.action = "consume"
        end
    elseif e.role == "markedSpell" then
        if e.device == "keyboard" then r.action = "cast"
        elseif e.device == "right" then r.action = "inspect"
        elseif e.spell >= 0 then r.action = "clear"
        else r.action = "assign" end
    elseif e.role == "guildSpell" and e.slot == 29 then
        r.action = "research"
    elseif e.down and e.role ~= "button" then
        r.action = "notice"
        if e.role == "radar" then
            r.notice = "Own clicks " .. e.clicks
            r.clicks = (e.clicks + 1) % 3
        else
            r.notice = e.role .. " " .. e.slot .. (if e.skillsArea then " skills" else "")
        end
    end
end

local function hero(e: api.HeroCommand, r: api.HeroCommandResult)
    if e.control == "button" and e.button == "journal" then r.action, r.prompt = "notice", "Hero owner" end
end

local function look(e: api.AdventureLook, r: api.AdventureLookResult)
    if e.phase == "prefix" then r.prefix = "Enhanced "
    elseif e.phase == "suffix" then r.suffix = " B" end
end

return {
    onAdventureLook = look,
    onScreenControls = api.at(200, controls),
    onScreenCommand = command,
    onScreenHint = hint,
    onHeroCommand = hero,
    onTownCommand = function(_e: api.TownCommand, _r: api.TownCommandResult) end,
}
