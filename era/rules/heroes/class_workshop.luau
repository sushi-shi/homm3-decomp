--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local World = require("../api/world")
local A = require("./class_traits")
local B = require("./class_blueprints")

local function townServices(e: E.ScreenOpened, _: E.ScreenOpenedResult)
    if not e.town or not e.town.visitor then return end
    local text = T.advanced_classes.workshop
    local function row(name: string, sprite: string, caption: string, help: string)
        local button = World.ui:button(name, sprite, 0, 0)
        if not button then return end
        button.caption = caption
        button.hint = help
        button.help = help
    end
    row("ac.smith", "upgrsmth.def", text.smith(), text.smithHelp())
    row("ac.enchanter", "enchant.def", text.enchanter(), text.enchanterHelp())
    row("ac.time", "avxmktt0.def", text.timeMarket(), text.timeMarketHelp())
end
return table.freeze({townServices = townServices, workshop = workshop})
