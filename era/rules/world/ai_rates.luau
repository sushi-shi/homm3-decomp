--!strict
local G = require("../api/game")

-- Aid ranks run from Easy through Insane. Each column of troops is a
-- creature tier, starting with tier one. Opening armies are separate.
local experience = {500, 1000, 2500, 5000, 10000}
local movement = {200, 300, 400, 500, 700}
local troops = {
    {2, 2, 1, 1, 0, 0, 0},
    {3, 3, 2, 2, 1, 0, 0},
    {5, 4, 3, 3, 2, 1, 0},
    {7, 6, 5, 4, 3, 1, 1},
    {7, 6, 5, 4, 3, 1, 1},
}

local function dailyExperience(q: G.Value): G.Term
    return {op = "add", n = experience[q.rank]}
end

local function dailyMovement(q: G.Value): G.Term
    return {op = "add", n = movement[q.rank]}
end

local function dailyMana(q: G.Value): G.Term
    return {op = "add", n = 5 * q.rank}
end

local function reinforcements(q: G.Value): G.Term
    return {op = "add", n = troops[q.rank][q.level]}
end

-- The base is the number lost. Difficulty aid returns half, rounded up,
-- only to surviving stacks. Field recovery also covers an emptied slot.
local function aidRecovery(q: G.Value): G.Term
    return {op = "add", n = -(q.base // 2)}
end

local function fieldRecovery(q: G.Value): G.Term?
    if q.level > 3 then return nil end
    local lost = math.ceil(q.base / (q.level + 2))
    return {op = "add", n = -lost}
end

-- The first travel lesson grants Town Portal and the second grants Fly.
local function travel(q: G.Value): G.Term
    return {op = "add", n = 5 + 5 * q.rank}
end

-- These two rules use the map difficulty index, from zero to four.
local function veterans(q: G.Value): G.Term
    return {op = "add", n = 1000 * q.rank * q.rank}
end

local function primary(q: G.Value): G.Term
    return {op = "add", n = 2500 * q.rank}
end

local function formula(fn: (G.Value, nil) -> G.Term?): G.Rule
    return {initial = nil, value = fn}
end

return table.freeze({
    experience = formula(dailyExperience),
    movement = formula(dailyMovement),
    mana = formula(dailyMana),
    troops = formula(reinforcements),
    aidRecovery = formula(aidRecovery),
    fieldRecovery = formula(fieldRecovery),
    travel = formula(travel),
    veterans = formula(veterans),
    primary = formula(primary),
})
