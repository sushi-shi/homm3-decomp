--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local controls = require("./enhancement_controls")

local function preferences(e: E.EnhancementStore, r: E.EnhancementStoreResult)
    r.defaults = if e.stored >= 0 then e.stored elseif e.launcher >= 0 then e.launcher else controls.defaults
    r.options = r.defaults
    -- A running map keeps the research decision made when its decks were seeded.
    if e.research >= 0 then
        local flag = controls.flags.research
        local other = bit32.band(r.defaults, bit32.bnot(flag))
        r.options = if e.research == 1 then bit32.bor(other, flag) else other
    end
    r.research = controls.enabled(r.options, controls.flags.research)
end

local function button(e: E.ScreenControls, r: E.ScreenControlsResult)
    if e.screen ~= "options" or r.count >= e.room then return end
    local item = r.items[r.count]
    item.name = "preferences"
    item.caption = T.gem_settings.title()
    item.help = T.gem_settings.openHint()
    r.count += 1
end

local function command(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.screen == "options" and controls.pressed(e, "preferences") then
        r.action = "panel"
        r.panel = "enhancements"
    end
end

type Option = {feature: string?, name: () -> string, help: () -> string}

local function window(e: E.Window, r: E.WindowResult)
    if e.window ~= "enhancements" then return end
    local text = T.gem_settings
    local options: {Option} = {
        {feature = "town_training", name = text.upgrades, help = text.upgradesHint},
        {feature = "spell_research", name = text.research, help = text.researchHint},
        {feature = "group_orders", name = text.confirmOrders, help = text.confirmOrdersHint},
        {feature = "group_orders", name = text.skipSiege, help = text.skipSiegeHint},
        {feature = "quick_commands", name = text.inspectAlly, help = text.inspectAllyHint},
        {feature = "quick_commands", name = text.inspectEnemy, help = text.inspectEnemyHint},
        {feature = "known_sites", name = text.bonuses, help = text.bonusesHint},
        {feature = "known_sites", name = text.recipes, help = text.recipesHint},
        {feature = nil, name = text.mapLabels, help = text.mapLabelsHint},
    }
    local function active(index: number): boolean
        local feature = options[index].feature
        return not feature or G.enabled(feature)
    end
    local function help(index: number): string
        local line = options[index].help()
        if not active(index) then
            line ..= " " .. text.unavailable()
        elseif index == 2 then
            line ..= " " .. (if e.values[9] ~= 0 then text.researchOn() else text.researchOff())
        end
        return line
    end

    local change = controls.change
    if e.action == "open" then
        change(r, "player", 30000, e.player)
        change(r, "hotkey", 30722, 1)
        change(r, "text", 0, 0, text.title())
        for index, option in ipairs(options) do
            local available = active(index)
            local hint = help(index)
            change(r, "frame", index, if available and e.values[index - 1] ~= 0 then 1 else 0)
            change(r, "hint", index, 0, hint)
            change(r, "text", index + 10, 0, option.name())
            change(r, "hint", index + 10, 0, hint)
            if not available then change(r, "enable", index, 0) end
        end
        change(r, "clear", 10, 6)
        change(r, "clear", 20, 6)
    elseif e.action == "release" and e.item == 30722 then
        r.close = "accept"
    elseif e.action == "press" or e.action == "right" then
        local index = if e.item > 10 then e.item - 10 else e.item
        if index < 1 or index > #options then return end
        if e.action == "right" then
            r.box.kind = "popup"
            r.box.text = help(index)
        elseif active(index) then
            r.sound = "Button.wav"
            local value = if e.values[index - 1] == 0 then 1 else 0
            r.values[index - 1] = value
            change(r, "frame", index, value)
        end
    end
end

return table.freeze({preferences = preferences, button = button, command = command, window = window})
