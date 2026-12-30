--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local World = require("../api/world")
local A = require("./class_traits")
local B = require("./class_blueprints")
local P = require("./class_panels")

local function workshopLesson(e: E.HeroLevel, r: E.EquipmentLesson)
    local levels = e.plan.levels
    if e.human then
        local text = T.advanced_classes.workshop
        local count = A.count(A.sets.Honor, e.leader.worn)
        if count < 2 then return end
        if A.chance(if count == 4 then 50 else 20) then
            local id = G.roll(0, 23)
            local old = levels[id]
            if old == 0 or (old == 1 and A.chance(50)) then
                local design = B.design(id)
                B.improve(r.upgrade, id, old)
                r.note = text.honorUpgrade({upgrade = design.name, level = old + 1, effect = design.effect})
            end
        end
        if count >= 3 and A.chance(25) then
            r.primary = G.roll(1, 4)
            r.praise = text.honorSkill()
        end
    elseif e.level > 5 and e.level <= 50 then
        for _ = 1, e.level do
            local id = G.roll(0, 23)
            if levels[id] == 0 and B.trained(e.leader, B.design(id).grades[1]) then
                B.improve(r.upgrade, id, 0)
                break
            end
        end
    end
end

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
return table.freeze({townServices = townServices, workshop = workshop, workshopLesson = workshopLesson})
