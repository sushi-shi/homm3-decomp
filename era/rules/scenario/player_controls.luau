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

-- One file per player for a quick save, and one per day of the week for
-- the S key and for the save at the end of the turn. The names do not
-- follow the language, so the rotation survives a change of it.
local function saveKey(e: E.KeyPressed, r: E.KeyPressedResult)
    local player = e.player
    if e.alt or e.ctrl or e.shift or not player or (e.key ~= C.key.s and e.key ~= C.key.f5) then return end
    r.handled = true
    local game, text = W.game, T.quick_savings
    local prefix = "P" .. tostring(player.color + 1) .. " "
    if e.key == C.key.f5 then
        if game:save(prefix .. "Quick") then W.ui:chat(text.saved()) end
    elseif game:save(prefix .. "Day " .. tostring(game.weekday)) then
        W.ui:chat(text.savedDay({day = game.weekday}))
    end
end

local function autosave(e: E.Autosaving, r: E.AutosavingResult)
    local player = e.player
    if player then r.name = "P" .. tostring(player.color + 1) .. " End " .. tostring(W.game.weekday) end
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

-- Optional reports a player does not want to see. The choice is saved with
-- the game and kept in the profile for the next one, one bit per color.
type Topic = {feature: string, muted: State.Saved<W.Player>, kept: State.Global, name: () -> string}
local topics: {Topic} = {
    {feature = "treasure_sense", muted = State.player("messages.sorcery"),
        kept = State.profile("MutedSorcery", 0), name = T.message_settings.treasureReports},
    {feature = "cards_of_prophecy", muted = State.player("messages.prophecy"),
        kept = State.profile("MutedProphecy", 0), name = T.message_settings.prophecyReports},
    {feature = "battle_choice", muted = State.player("messages.combat"),
        kept = State.profile("MutedCombat", 0), name = T.message_settings.quickCombat},
}

local function recallMessages(_: E.MapPrepared, _r: E.MapPreparedResult)
    for color = 0, 7 do
        local player = W.game:player(color)
        if not player then continue end
        for _, topic in ipairs(topics) do
            topic.muted:mark(player, bit32.btest(topic.kept:get(), bit32.lshift(1, color)))
        end
    end
end

local function options(_: E.ScreenOpened, _r: E.ScreenOpenedResult)
    local row = W.ui:row("messages", T.message_settings.caption())
    if row then row.help = T.message_settings.help() end
end

local function openMessages(e: E.Clicked, r: E.ClickedResult)
    local player = e.player
    if not player then return end
    r.handled = true
    local text = T.message_settings
    local shown: {Topic}, rows: {string}, marked: {number} = {}, {}, {}
    for _, topic in ipairs(topics) do
        if G.enabled(topic.feature) then
            table.insert(shown, topic)
            table.insert(rows, topic.name())
            if topic.muted:on(player) then table.insert(marked, #rows) end
        end
    end
    if #shown == 0 then
        W.ui:message(text.none())
        return
    end
    local chosen = W.ui:check(text.title(), rows, marked)
    if not chosen then return end
    local seat = bit32.lshift(1, player.color)
    for i, topic in ipairs(shown) do
        local mute = table.find(chosen, i) ~= nil
        topic.muted:mark(player, mute)
        local others = bit32.band(topic.kept:get(), bit32.bnot(seat))
        topic.kept:set(if mute then bit32.bor(others, seat) else others)
    end
end

return table.freeze({
    attackKeys = attackKeys, mode = mode, saveKey = saveKey, autosave = autosave,     movement = movement, mana = mana, reorder = reorder, readSign = readSign, recallSign = recallSign,
    renameHero = renameHero, renameTown = renameTown, heroNameHint = heroNameHint,
    townNameHint = townNameHint, recallMessages = recallMessages,
    options = options, openMessages = openMessages,
})
