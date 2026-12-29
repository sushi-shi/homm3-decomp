--!strict
--@option 351
-- ERA Scripts 351. Coverage lasts through tomorrow and ends on combat.
local api = require("./api")
local ids = require("./ids")
local say = require("./text_es351").say

local function setup(_: api.Scenario, r: api.ScenarioResult)
    r.veil, r.veilMorale, r.disguises = true, -1, ids.creature.darknessDragon
end

local function visit(e: api.AdventureUse, r: api.AdventureUseResult)
    local site = e.offer
    if site.visit.object ~= ids.object.coverOfDarkness then return end
    -- Every visitor learns the rule, even if the weekly charge is spent.
    local option = r.options[0]
    r.mode, r.pick, option.id, option.change.mark = "give", 1, 1, "weekly"
    if site.used then
        r.text = say("es.351.objVisited")
    elseif site.remaining >= 2 then
        r.text = say("es.351.heroVisited")
    else
        option.change.duration = 2
        r.text = say("es.351.visit")
    end
end

local function hint(e: api.AdventureQuery, r: api.AdventureQueryResult)
    local site = e.offer
    local popup = e.purpose == "popup"
    if (not popup and e.purpose ~= "hint") or site.visit.object ~= ids.object.coverOfDarkness then return end
    r.handled = true
    r.hint = say("es.351.name")
    if site.known then r.hint ..= (if popup then "\n" else " ") .. say("es.351.desc") end
    r.hint ..= (if popup then "\n\n" else " ") .. say(if site.seen and site.used then "es.visited" else "es.notVisited")
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "building" and e.id == ids.town.necropolis and e.subject == 17 then
        r.text = say("es.351.buildingDesc")
    end
end
return { onScenario = setup, onAdventureUse = visit, onAdventureQuery = hint, onDescription = describe }
