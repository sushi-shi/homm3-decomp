--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local N = require("../api/numbers")
local W = require("../api/world")
local words = require("../api/text").divest_dwellings
local Divine = require("../world/divine_dwellings")

local dwelling = {[C.object.creatureGenerator1] = true, [C.object.creatureGenerator4] = true}

type Group = {creature: C.Creature, count: number}

-- Whether the guards can take every group in, merged with their kind or in
-- a free place.
local function fits(guards: W.Army, groups: {Group}): boolean
    local present: {[number]: boolean} = {}
    local free = 7
    for _, troop in ipairs(guards.troops) do
        present[troop.creature] = true
        free -= 1
    end
    for _, group in ipairs(groups) do
        if not present[group.creature] then
            present[group.creature] = true
            free -= 1
        end
    end
    return free >= 0
end

-- Shift-click on an own dwelling. Transfer Ownership comes first and lets
-- the click pass when the player chooses to divest.
local function release(e: E.Clicked, r: E.ClickedResult)
    local owner, place = e.player, e.object
    if not owner or not place then return end
    if not dwelling[place.site] or place.owner ~= owner or Divine.holds(place) then return end
    r.handled = true
    local ui = W.ui
    local groups: {Group} = {}
    local pictures: {number} = {}
    for slot = 0, 3 do
        local creature, count = place:unit(slot) or C.creature.none, place:recruits(slot) or 0
        if creature < 0 then continue end
        table.insert(pictures, C.picture.monster)
        table.insert(pictures, N.crowd(creature, count))
        if count > 0 then table.insert(groups, {creature = creature, count = count}) end
    end
    local guards = place.guards
    if not guards or not fits(guards, groups) then
        ui:message(words.crowded())
        return
    end
    local text = "{" .. place.name .. "}\n\n" .. owner.banner .. "\n\n" .. words.release()
    if not ui:ask(text, pictures) or place.owner ~= owner then return end
    for _, group in ipairs(groups) do guards:add(group.creature, group.count) end
    for slot = 0, 3 do
        if (place:recruits(slot) or 0) > 0 then place:setRecruits(slot, 0) end
    end
    place:claim(nil)
end

return table.freeze({release = release})
