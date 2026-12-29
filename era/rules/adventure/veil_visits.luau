--!strict
local E = require("../api/events")
local C = require("../api/catalog")
local T = require("../api/text")
local Site = require("./site_codes")
local A = require("./site_offers")
local necropolis, coverBuilding = 4, 17

local function darkness(_e: E.Scenario, r: E.ScenarioResult)
    r.veil = true
    r.veilMorale = -1
    r.veilTown = necropolis
    r.veilBuilding = coverBuilding
    r.disguises = C.creature.darknessDragon
    -- A disguise only helps against a human opponent.
    r.disguiseLevels.computer = 3
    r.disguiseLevels.networkComputer = 3
    r.disguiseLevels.networkHuman = 3
end

local function shroud(e: E.Description, r: E.DescriptionResult)
    if e.kind == "building" and e.id == necropolis and e.subject == coverBuilding then
        r.text = T.cover_of_darkness.morale()
    end
end

local function shelter(e: E.AdventureUse, r: E.AdventureUseResult)
    local site = e.offer
    if site.visit.object ~= Site.cover then return end
    local change = A.offer(r, "give")
    change.mark = "weekly"
    if site.used then
        r.text = T.cover_of_darkness.spent()
    elseif site.remaining >= 2 then
        r.text = T.cover_of_darkness.alreadyHidden()
    else
        change.duration = 2
        r.text = T.cover_of_darkness.concealed()
    end
end

local function hint(e: E.AdventureQuery, r: E.AdventureQueryResult)
    local site = e.offer
    if site.visit.object ~= Site.cover or (e.purpose ~= "hint" and e.purpose ~= "popup") then return end
    local cover = T.cover_of_darkness
    local text = if not site.known then cover.name()
        elseif e.purpose == "popup" then cover.description() else cover.hint()
    if site.seen then
        text ..= " " .. (if site.used then cover.used() else cover.available())
    end
    r.handled = true
    r.hint = text
end

return table.freeze({ darkness = darkness, shroud = shroud, shelter = shelter, hint = hint })
