--!strict
--@script 14
--@option 194
-- WoG 194. A visitor may decline, learn, pay for Advanced, or forget the skill.
local api = require("./api")
local say = require("./text_wog_14").say

local ids = require("./ids")
local gold = ids.resource.gold

local function offer(e: api.AdventureUse, r: api.AdventureUseResult)
    local visitor, lesson = e.offer.visit, e.offer.lesson
    if visitor.object ~= ids.object.witchHut or not visitor.human or e.companion.status == "alive" then return end
    r.mode = "refuse"
    if lesson.kind ~= "secondary" then return end
    if lesson.mastery == 0 and lesson.full then
        r.text = say("164000", {["Z-1"]=lesson.name})
        return
    end
    local level = lesson.mastery
    local picture = r.pictures[0]
    picture.kind = 20
    picture.id = lesson.topic*3+2+(if level >= 2 then level else level + 1)
    local yes = r.options[0]
    if level >= 2 then
        -- "No" makes the witch angry. The hero forgets the skill.
        r.mode, r.text, yes.id = "confirm", say("164001"), 3
        local no = r.options[1]
        no.id, no.change.forgetSkill, no.after = 4, true, say("164002")
    elseif level == 0 then
        r.mode, r.text, yes.id = "confirm", say("164003", {["Z-1"]=lesson.name}), 1
        yes.change.promote, yes.again = true, true
    else
        local price = 3000
        local enough = visitor.wallet.resources[gold] >= price
        r.pictures[1].kind, r.pictures[1].id = gold, price
        r.text = say(if enough then "164005" else "164004", {["Z-1"]=lesson.name})
        if enough then
            r.mode, yes.id = "confirm", 2
            yes.change.promote = true
            yes.change.payment.change[gold] = -price
        end
    end
end

-- Lines 167 to 178 run after the computer takes the ordinary lesson.
local function finish(e: api.AdventureEnd, r: api.AdventureEndResult)
    if e.visit.object ~= ids.object.witchHut or e.visit.human then return end
    if not e.arrived or not e.sameObject or e.outcome ~= "normal" then return end
    if e.progress.skill >= 0 and e.progress.mastery == 1 and e.visit.wallet.resources[gold] >= 500 then
        r.change.promote = true
        r.change.payment.change[gold] = -500
    end
end

return {onAdventureUse=offer, onAdventureEnd=finish}
