--!strict
local E = require("../api/events")
local T = require("../api/text")
local W = require("../api/world")
local controls = require("./enhancement_controls")
local Preferences = require("./preferences")

local market, camp, university = 7, 78, 104
local bank, derelict, utopia, crypt, shipwreck = 16, 24, 25, 84, 85

local function guarded(id: number): boolean
    return id == bank or id == utopia or id == shipwreck or id == derelict or id == crypt
end

local function seeGuards(e: E.AdventureEnter, r: E.AdventureEnterResult)
    -- Defenders are visible before the fight even if the hero never returns.
    if guarded(e.visit.object) then r.task = "remember" end
end

local function remember(e: E.AdventureEnd, r: E.AdventureEndResult)
    if not e.arrived or not e.sameObject then return end
    local id = e.visit.object
    if id == market or id == camp or guarded(id) then r.task = "remember" end
end

local function siteHint(e: E.AdventureLook, r: E.AdventureLookResult)
    if not e.seen or (e.phase ~= "popup" and e.phase ~= "hover") then return end
    if e.object == market then
        if e.popup then
            r.show = "market"
            return
        end
        local count = 0
        for i = 0, #e.items - 1 do
            if e.items[i].label ~= "" then count += 1 end
        end
        local text = T.known_sites
        local stock = if count == 1 then text.oneArtifact() else text.stock({count = count})
        r.text = (if e.map then "\n" else " ") .. stock
    elseif e.popup then
        if e.object == camp and e.quantity >= 0 then
            r.show = "camp"
        elseif e.object == university and e.hero >= 0 then
            r.show = "school"
        elseif e.available and guarded(e.object) then
            r.show = "guards"
            r.caption = T.known_sites.lastGuards({site = e.title})
        end
    end
end

local function display(e: E.Window, r: E.WindowResult)
    if e.window ~= "market" or e.action ~= "open" then return end
    local change = controls.change
    change(r, "text", 36, 0, T.known_sites.market())
    change(r, "text", 37, 0, T.known_sites.lastSeen({day = e.values[28]}))
    for i = 0, 6 do
        local widget = 5 * i + 1
        if e.values[i] < 0 then
            change(r, "clear", widget, 6)
        else
            change(r, "frame", widget, e.values[i])
            for j = 0, 2 do
                change(r, "text", widget + 2 + j, 0, tostring(e.values[(j + 1) * 7 + i]))
            end
        end
    end
end

-- Without the menu of Game enhancements both notes are on.
local function artifactHint(_: E.Configuring, _r: E.ConfiguringResult)
    local rules = W.game.rules
    rules.artifactSkills = Preferences.on("artifactSkills")
    rules.artifactParts = Preferences.on("artifactParts")
end

return table.freeze({
    seeGuards = seeGuards, remember = remember, siteHint = siteHint, display = display, artifactHint = artifactHint,
})
