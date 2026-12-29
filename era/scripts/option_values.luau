--!strict
--@library
-- The options of the Difficulty Mod in the "values" of its windows, which hand
-- them to each other: 13 opens 44 and 45, 44 opens 47 and 168. From "written" on
-- stands a copy, as the options are in the file; Cancel takes them from there.
local api = require("./api")
type R = api.WindowResult

-- era_difficulty.cpp has the same places in enum OptionValue.
local v = table.freeze({ai=0, guards=1, neutrals=2, hide=3, face=4, reward=5, sizes=6, promote=7, redouble=8,
    nextGuards=9, nextNeutrals=10, rising=11, riseDay=12, growing=13, before=14, file=15, mixed=16, humanAI=17,
    preset=18, minimum=19, maximum=20, spread=21, scale=22, human=23, aggression=24, relentless=25,
    byFaction=26, allied=27, move=28, low=29, high=30, exact=31, regular=32,
    static=33, random=34, percent=35, level=36, daily=37, computer=38, ranks=39, free=40, revive=41,
    written=48})

type Part = "all" | "mixed" | "henchmen"
local function covers(part: Part, i: number): boolean
    if part == "mixed" then return i == v.mixed or i >= v.preset and i <= v.regular end
    if part == "henchmen" then return i >= v.static and i <= v.revive end
    return i < v.sizes or i == v.rising or i == v.riseDay or i >= v.mixed
end

local function write(r: R, part: Part)
    for i = 0, v.written - 1 do
        if covers(part, i) then r.values[v.written + i] = r.values[i] end
    end
end
local function restore(r: R, part: Part)
    for i = 0, v.written - 1 do
        if covers(part, i) then r.values[i] = r.values[v.written + i] end
    end
end
return {v=v, write=write, restore=restore}
