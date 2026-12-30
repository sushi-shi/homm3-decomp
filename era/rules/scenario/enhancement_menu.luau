--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local Preferences = require("./preferences")

-- The engine draws the labels and the movement hint by itself.
local function apply()
    local rules = W.game.rules
    rules.movementHint = true
    rules.mapLabels = Preferences.on("mapLabels")
    if G.enabled("known_sites") then
        rules.artifactSkills = Preferences.on("artifactSkills")
        rules.artifactParts = Preferences.on("artifactParts")
    end
end

local function configure(_: E.Configuring, _r: E.ConfiguringResult)
    apply()
end

local function begin(_: E.MapPrepared, _r: E.MapPreparedResult)
    Preferences.settle()
end

local function button(_: E.ScreenOpened, _r: E.ScreenOpenedResult)
    local row = W.ui:row("preferences", T.gem_settings.title())
    if row then row.help = T.gem_settings.openHint() end
end

type Option = {feature: string?, choice: Preferences.Name, name: () -> string, help: () -> string}

-- The frames of checkbox.def. Those between them are for a pressed box.
export type Checkbox = number
local checkbox = table.freeze({empty = 0, ticked = 2})

-- +--------------------------------+
-- |        Game enhancements       |
-- | [x] Town upgrades              |   nine rows of 28 pixels
-- | [ ] Confirm group orders       |
-- |             [OK]               |
-- +--------------------------------+
local function menu()
    local text = T.gem_settings
    local options: {Option} = {
        {feature = "town_training", choice = "upgrades", name = text.upgrades, help = text.upgradesHint},
        {feature = "spell_research", choice = "research", name = text.research, help = text.researchHint},
        {feature = "group_orders", choice = "confirmOrders", name = text.confirmOrders, help = text.confirmOrdersHint},
        {feature = "group_orders", choice = "skipSiege", name = text.skipSiege, help = text.skipSiegeHint},
        {feature = "quick_commands", choice = "ally", name = text.inspectAlly, help = text.inspectAllyHint},
        {feature = "quick_commands", choice = "enemy", name = text.inspectEnemy, help = text.inspectEnemyHint},
        {feature = "known_sites", choice = "artifactSkills", name = text.bonuses, help = text.bonusesHint},
        {feature = "known_sites", choice = "artifactParts", name = text.recipes, help = text.recipesHint},
        {feature = nil, choice = "mapLabels", name = text.mapLabels, help = text.mapLabelsHint},
    }
    local width, pitch, top = 384, 28, 56
    local window = W.ui:window(width, top + pitch * #options + 64)
    if not window then return end
    window:text(20, 20, width - 40, 24, text.title()).color = C.textColor.primaryHighlight
    local marks: {W.Item} = {}
    local names: {W.Item} = {}
    local set: {boolean} = {}
    for i, option in ipairs(options) do
        local y = top + pitch * (i - 1)
        local mark = window:button(32, y, "checkbox.def", C.key.none)
        if not mark then return end
        local name = window:text(64, y, width - 96, 18, option.name())
        name.centered = false
        local feature = option.feature
        local available = not feature or G.enabled(feature)
        local help = option.help()
        if not available then
            help ..= " " .. text.unavailable()
        elseif option.choice == "research" then
            help ..= " " .. (if Preferences.on("research") then text.researchOn() else text.researchOff())
        end
        set[i] = available and Preferences.chosen(option.choice)
        mark.frame = if set[i] then checkbox.ticked else checkbox.empty
        mark.enabled = available
        mark.help = help
        name.help = help
        name.clickable = available
        marks[i], names[i] = mark, name
    end
    window:okay(width // 2 - 32, top + pitch * #options + 12)
    while true do
        local item = window:wait()
        local row: C.Row = 0
        for i = 1, #options do
            if item == marks[i] or item == names[i] then row = i end
        end
        if row == 0 then break end
        set[row] = not set[row]
        marks[row].frame = if set[row] then checkbox.ticked else checkbox.empty
        Preferences.choose(options[row].choice, set[row])
    end
    apply()
end

local function open(_: E.Clicked, r: E.ClickedResult)
    r.handled = true
    menu()
end

return table.freeze({checkbox = checkbox, configure = configure, begin = begin, button = button, open = open})
