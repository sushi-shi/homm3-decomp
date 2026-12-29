--!strict
local E = require("../api/events")

local function strength(t: E.Company): number
    return t.count * math.max(0, t.fight)
end

local function power(party: E.SearchParty): number
    local total = 0
    for i = 0, #party.troops - 1 do
        local t = party.troops[i]
        if t.unit >= 0 and t.count > 0 then
            total = math.min(9223372036854775807, total + strength(t))
        end
    end
    return total
end

local function eligible(t: E.Company, kind: number): boolean
    if t.unit < 0 or t.count <= 0 then return false end
    if kind == 1 then return not t.shooter and not t.flyer end
    if kind == 2 then return t.shooter end
    if kind == 3 then return t.flyer end
    if kind == 4 then return t.living end
    return true
end

local function score(t: E.Company, by: number): number
    if by == 0 then return t.level end
    if by == 1 then return t.fight end
    if by == 2 then return t.count end
    if by == 3 then return strength(t) end
    return t.experience
end

-- Keep the earliest stack on ties, including after the hero rearranges it.
local function selectSlot(party: E.SearchParty, kind: number, by: number, least: boolean): number
    local slot, best = -1, 0
    for i = 0, #party.troops - 1 do
        local t = party.troops[i]
        if eligible(t, kind) then
            local value = score(t, by)
            if slot < 0 or (if least then value < best else value > best) then
                slot = i
                best = value
            end
        end
    end
    return slot
end

local function rescueSlot(party: E.SearchParty, force: number): number
    for i = 0, #party.troops - 1 do
        if party.troops[i].unit < 0 then return i end
    end
    local weakest = selectSlot(party, 0, 3, true)
    if weakest >= 0 and strength(party.troops[weakest]) < force // 3 then return weakest end
    return -1
end

return table.freeze({strength = strength, power = power, selectSlot = selectSlot, rescueSlot = rescueSlot})
