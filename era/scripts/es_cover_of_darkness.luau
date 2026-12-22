--!strict
-- ERA Scripts 351. Coverage lasts through tomorrow and ends on combat.
local api = require("./api")
local ids = require("./ids")
local t = require("./english").es351

local function setup(_: api.Scenario, r: api.ScenarioResult)
    r.veil, r.veilMorale, r.visions = true, -1, ids.creature.darknessDragon
end

local function visit(e: api.Cover, r: api.CoverResult)
    if e.used then
        r.notice = t.objVisited
    elseif e.remaining >= 2 then
        r.notice = t.heroVisited
    else
        r.days = 2
        r.notice = t.visit
    end
    r.hint = t.name
    if e.known then r.hint ..= (if e.popup then "\n" else " ") .. t.desc end
    r.hint ..= (if e.popup then "\n\n" else " ") .. (if e.seen and e.used then "(Visited)" else "(Not visited)")
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "building" and e.id == ids.town.necropolis and e.subject == 17 then
        r.text = t.buildingDesc
    end
end
return { onScenario = setup, onCover = visit, onDescription = describe }
