--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local A = require("./site_offers")
local Site = require("./site_codes")

local function witch(e: E.AdventureUse, r: E.AdventureUseResult)
    local visit, lesson = e.offer.visit, e.offer.lesson
    if visit.object ~= Site.witchHut or e.companion.status == "alive" or lesson.kind ~= "secondary" then return end
    local text = T.witch_huts
    local skill = lesson.name
    A.picture(r.pictures[0], A.skill,
        3 * lesson.topic + 2 + math.clamp(if lesson.mastery == 1 then 2 else lesson.mastery, 1, 3))
    if lesson.mastery == 0 then
        if lesson.full then
            r.mode = "refuse"
            r.text = text.full({skill = skill})
            return
        end
        A.offer(r, "confirm").promote = true
        r.options[0].again = true
        r.text = text.basic({skill = skill})
    elseif lesson.mastery == 1 then
        local fee = G.measure("cost", 0)
        A.picture(r.pictures[1], C.resource.gold, fee)
        if visit.wallet.resources[C.resource.gold] < fee then
            r.mode = "refuse"
            r.text = text.poor({skill = skill, gold = fee})
            return
        end
        local change = A.offer(r, "confirm")
        change.promote = true
        change.payment.change[C.resource.gold] = -fee
        r.text = text.advanced({skill = skill, gold = fee})
    elseif visit.human then
        A.offer(r, "confirm").forgetSkill = true
        r.text = text.forget({skill = skill})
        r.options[0].after = text.removed({skill = skill})
    else
        r.mode = "refuse"
    end
end

return table.freeze({witch = witch})
