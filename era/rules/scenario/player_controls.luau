--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")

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

-- Right-click texts of the bars in the hero list.
local function movement(e: E.Describing, r: E.DescribingResult)
    local hero = e.hero
    if not hero then return end
    local text = T.movement_bar
    local info = {hero = hero.name, points = hero.movement}
    r.text = if hero:blessed(C.object.stables) then text.visited(info) else text.notVisited(info)
end

local function mana(e: E.Describing, r: E.DescribingResult)
    local hero = e.hero
    if not hero then return end
    local text = T.mana_bar
    local info = {hero = hero.name, points = hero.mana}
    r.text = if hero:blessed(C.object.magicWell) then text.used(info) else text.unused(info)
end

-- Shift puts an entry of the hero or town list first, Alt exchanges it
-- with the first one.
type Row = {row: number}
local function lift(entry: Row, first: Row, exchange: boolean)
    local from = entry.row
    entry.row = 1
    if exchange then first.row = from end
end

local function reorder(e: E.Clicked, r: E.ClickedResult)
    local player, hero, town = e.player, e.hero, e.town
    if not (e.shift or e.alt) or not player then return end
    if e.item == "townLocator" and town and town.row > 1 then
        for _, other in ipairs(player.towns) do
            if other.row == 1 then
                lift(town, other, e.alt)
                r.handled = true
                return
            end
        end
    elseif (e.item == "heroLocator" or e.item == "heroPortrait") and hero and hero.row > 1 then
        for _, other in ipairs(player.heroes) do
            if other.row == 1 then
                lift(hero, other, e.alt)
                r.handled = true
                return
            end
        end
    end
end

-- One bit per player who has read the sign.
local readers = State.object("signs.readers")

local function readSign(e: E.Visited, _: E.VisitedResult)
    local hero, sign = e.hero, e.object
    local player = hero and hero.owner
    if not e.human or not player or not sign or sign.kind ~= C.object.sign then return end
    -- The visit has happened even if the player declines to write.
    readers:set(sign, bit32.bor(readers:get(sign), bit32.lshift(1, player.color)))
    if not W.ui:ask(T.signs.ask()) then return end
    local line = W.ui:input("", T.signs.title(), 63)
    if line and string.find(line, "%S") then sign:inscribe(line) end
end

local function recallSign(e: E.Looking, r: E.LookingResult)
    local player, sign = e.player, e.object
    if player and sign and sign.kind == C.object.sign
        and bit32.btest(readers:get(sign), bit32.lshift(1, player.color)) then
        r.text = sign.inscription
    end
end

local function renameHero(e: E.Clicked, r: E.ClickedResult)
    local hero = e.hero
    if e.shift or e.ctrl or e.alt or not hero or hero.owner ~= e.player then return end
    r.handled = true
    local text = T.rename_hero
    local name = W.ui:input(text.title({name = hero.name}), text.prompt(), 12)
    if name then hero:rename(name) end
end

local function renameTown(e: E.Clicked, r: E.ClickedResult)
    local town = e.town
    if e.shift or e.ctrl or e.alt or not town or town.owner ~= e.player then return end
    r.handled = true
    local text = T.rename_town
    local name = W.ui:input(text.title({name = town.name}), text.prompt(), 63)
    if name then town:rename(name) end
end

local function heroNameHint(e: E.Describing, r: E.DescribingResult)
    local hero = e.hero
    if hero and hero.owner == e.player then r.text = T.rename_hero.hint() end
end

local function townNameHint(e: E.Describing, r: E.DescribingResult)
    local town = e.town
    if town and town.owner == e.player then r.text = T.rename_town.hint() end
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
    movement = movement, mana = mana, reorder = reorder, readSign = readSign, recallSign = recallSign,
    renameHero = renameHero, renameTown = renameTown, heroNameHint = heroNameHint,
    townNameHint = townNameHint, preferences = preferences,
    messages = messages, options = options, openMessages = openMessages,
})
