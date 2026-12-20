--!strict
--@library
local api = require("./api")
local ids = require("./ids")
local s = ids.skill

local function skills(mastery: {read [number]: number}, warfare: number): {number}
    local learned: {number} = {}
    local listed = false
    for skill = 0, 27 do
        if mastery[skill] > 0 then
            if warfare > 0 and (skill == s.ballistics or skill == s.artillery or skill == s.firstAid) then
                if not listed then table.insert(learned, warfare) end
                listed = true
            else
                table.insert(learned, skill)
            end
        end
    end
    return learned
end

local function names(fields: typeof(ids.skill) | typeof(ids.creature) | typeof(ids.spell) | typeof(ids.artifact)): {string}
    local result: {string} = {}
    for key, id in fields do
        local text = string.gsub(key, "(%l)(%u)", "%1 %2")
        result[id] = string.upper(string.sub(text, 1, 1)) .. string.sub(text, 2)
    end
    return table.freeze(result)
end

local function add(e: api.Visit, r: api.VisitResult, unit: number, number: number): boolean
    if unit < 0 or e.costs[unit] < 0 or number < 1 then return false end
    local free = -1
    for i = 0, 6 do
        if r.units[i] == unit then
            if r.counts[i] + number > 2147483647 then return false end
            r.counts[i] += number
            return true
        end
        if r.units[i] < 0 and free == -1 then free = i end
    end
    if free < 0 then return false end
    r.units[free], r.counts[free] = unit, number
    return true
end

-- List at most seven choices and leave the eighth button for navigation.
local function page(r: api.VisitResult, options: {string}, first: number, phase: number)
    r.action, r.phase = "menu", phase
    for i = 0, 6 do r.choices[i] = options[first+i] or "" end
    if #options >= first+7 then r.choices[7] = "More..." end
end

return table.freeze({skills=skills, skill=names(ids.skill), unit=names(ids.creature),
    spell=names(ids.spell), item=names(ids.artifact), add=add, page=page})
