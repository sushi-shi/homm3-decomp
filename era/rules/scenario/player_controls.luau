--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")

type Mode = "melee" | "ranged" | "magic"
local modes: {Mode} = {"melee", "ranged", "magic"}

local function attackKeys(_e: E.EngineOptions, r: E.EngineOptionsResult)
    for digit, action in ipairs(modes) do
        r.battleKeys[digit] = action
    end
end

local function mode(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.screen ~= "battle" or e.device ~= "keyboard" or not e.down or e.alt or e.ctrl or e.key ~= "digit"
        or not e.localSide or e.actor < 0 or e.actor == C.creature.astralSpiritA or e.actor == C.creature.astralSpiritD
        or e.digit < 1 or e.digit > #modes then return end
    r.action = "mode"
    r.mode = modes[e.digit]
end

local function saveKey(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.screen ~= "adventure" or e.device ~= "keyboard" or not e.down or e.network
        or e.alt or e.ctrl or e.shift or (e.key ~= "S" and e.key ~= "F5") then return end
    r.action = "save"
    r.save = if e.key == "S" then "S" else "F5"
end

local playerNumber = {red = 1, blue = 2, tan = 3, green = 4, orange = 5, purple = 6, teal = 7, pink = 8}

local function slot(e: E.Save, r: E.SaveResult)
    -- Changing the notification language must leave the rotation intact.
    local player = "P" .. tostring(playerNumber[e.color]) .. " "
    if e.key == "F5" then
        r.slot = player .. "Quick"
        r.notice = T.quick_savings.saved()
    else
        local prefix = if e.key == "S" then "Day " else "End "
        r.slot = player .. prefix .. tostring(e.weekday)
        if e.key == "S" then r.notice = T.quick_savings.savedDay({day = e.weekday}) end
    end
end

local function wallpaper(_: E.Scenario, r: E.ScenarioResult)
    r.wallpapers = true
end

local function movement(e: E.HeroBar, r: E.HeroBarResult)
    if e.spells then return end
    local text = T.movement_bar
    local info = {hero = e.name, points = e.points}
    r.text = if e.visited then text.visited(info) else text.notVisited(info)
end

local function mana(e: E.HeroBar, r: E.HeroBarResult)
    if not e.spells then return end
    local text = T.mana_bar
    local info = {hero = e.name, points = e.points}
    r.text = if e.visited then text.used(info) else text.unused(info)
end

local function reorder(e: E.Reorder, r: E.ReorderResult)
    -- Both commands act on the whole list regardless of its scroll offset.
    if e.selected > 0 then
        r.action = if e.alt then "swap" elseif e.shift then "first" else "none"
    end
end

local function sign(_: E.SignPost, r: E.SignPostResult)
    r.ask = T.signs.ask()
    r.title = T.signs.title()
end

local function renameHero(e: E.Rename, r: E.RenameResult)
    if e.kind ~= "hero" or e.owner ~= e.player then return end
    local text = T.rename_hero
    r.hint = text.hint()
    r.title = text.title({name = e.name})
    r.prompt = text.prompt()
end

local function renameTown(e: E.Rename, r: E.RenameResult)
    if e.kind ~= "town" or e.owner ~= e.player then return end
    local text = T.rename_town
    r.hint = text.hint()
    r.title = text.title({name = e.name})
    r.prompt = text.prompt()
end

local function preferences(_: E.MapOptions, r: E.MapOptionsResult)
    r.messages = true
end

local function messages(_: E.MessageMenu, r: E.MessageMenuResult)
    local text = T.message_settings
    r.title = text.title()
    if G.enabled("treasure_sense") then r.rows[0] = text.treasureReports() end
    if G.enabled("cards_of_prophecy") then r.rows[1] = text.prophecyReports() end
    if G.enabled("battle_choice") then r.rows[2] = text.quickCombat() end
    for i = 0, #r.rows - 1 do
        if r.rows[i] ~= "" then return end
    end
    r.none = text.none()
end

local function options(e: E.ScreenControls, r: E.ScreenControlsResult)
    if e.screen ~= "options" or r.count >= e.room then return end
    local button = r.items[r.count]
    button.name = "messages"
    button.caption = T.message_settings.caption()
    button.help = T.message_settings.help()
    r.count += 1
end

local function openMessages(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.screen == "options" and e.device == "left" and not e.down and e.button == "messages" then
        r.action = "panel"
        r.panel = "messages"
    end
end

return table.freeze({
    attackKeys = attackKeys, mode = mode, saveKey = saveKey, slot = slot, wallpaper = wallpaper,
    movement = movement, mana = mana, reorder = reorder, sign = sign,
    renameHero = renameHero, renameTown = renameTown, preferences = preferences,
    messages = messages, options = options, openMessages = openMessages,
})
