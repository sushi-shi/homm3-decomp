--!strict
--@setting 511
--@script 53
--@option 220
-- WoG 220. Towns that nobody owns get a type out of the allowed ones. The player marks them at
-- the start of a map; the setting holds the marks of the first time, a bit for each type. The
-- levels of their troops stay, and new levels of the Mage Guild get spells.
local api = require("./api")
local box = require("./box")
local say = require("./text_wog_53").say
local guildCeiling = require("./wog").guildCeiling
local TOWER = 2

-- Draw without replacement. A map can prohibit the entire level.
local function fill(e: api.TownSelection, slots: {[number]: number}, count: number, spells: {number})
    local available: {number} = {}
    for _, id in spells do
        if not e.disabled[id] then table.insert(available, id) end
    end
    for slot = 0, count - 1 do
        if #available == 0 then
            slots[slot] = -1
        else
            local pick = 1 + api.draw(0, #available-1)
            slots[slot] = available[pick]
            table.remove(available, pick)
        end
    end
end

-- Line 1411.
local function ask(e: api.TownTypes, r: api.TownTypesResult, setting: number)
    local rows: {string}, marked: {[number]: boolean} = {}, {}
    for town = 0, 8 do
        rows[town+1] = e.names[town]
        marked[town] = bit32.btest(if e.last < 0 then setting else e.last, 2^town)
    end
    box.check(r.box, say("wog.220.header"), rows, marked)
    r.deny = say("wog.220.deny")
end

local function selectTown(e: api.TownSelection, r: api.TownSelectionResult)
    if bit32.btest(e.allowed, 2^e.faction) then return end
    local allowed: {number} = {}
    for town = 0, 8 do
        if bit32.btest(e.allowed, 2^town) then table.insert(allowed, town) end
    end
    if #allowed == 0 then return end
    local old, new = e.faction, allowed[1 + api.draw(0, #allowed-1)]
    r.faction = new
    for slot = 0, 6 do
        if e.tiers[slot] >= 0 then
            local upgraded = api.draw(0, 1)
            if e.tiers[slot] < 7 then r.line[slot] = e.tiers[slot] + 7*upgraded end
        end
    end
    local previous = guildCeiling(old)
    r.level = guildCeiling(new)
    r.allowFourth = previous < 4 and r.level >= 4
    r.allowFifth = previous < 5 and r.level >= 5
    if r.allowFourth then
        fill(e, r.fourth, if new == TOWER then 3 else 2, {19,58,23,38,50,59,29,56,22,55,65,48,7,9})
    end
    if r.allowFifth then
        fill(e, r.fifth, if new == TOWER then 2 else 1, {18,36,40,66,67,68,69,6,8})
    end
end

return { onTownTypes = ask, onTownSelection = selectTown }
