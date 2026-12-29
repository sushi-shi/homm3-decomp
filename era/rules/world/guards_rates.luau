--!strict
local G = require("../api/game")

-- Ranks one through seven are creature tiers. The weekly rate applies
-- after ordinary growth. Reserves extend the map limit of 4,000.
local weeklyRate = table.freeze({1500, 1000, 900, 800, 700, 600, 600})
local reserve = table.freeze({36000, 26000, 21000, 16000, 12000, 8000, 6000})

local function reinforcements(q: G.Value): G.Term
    return {op = "baseRate", n = weeklyRate[q.rank]}
end

local function capacity(q: G.Value): G.Term
    return {op = "add", n = reserve[q.rank]}
end

-- Map difficulty runs from Easy to Impossible. A higher creature tier
-- increases the time needed to earn each rank in pairs of tiers.
local days = table.freeze({14, 7, 5, 4, 3})
local function training(q: G.Value): G.Term
    return {op = "add", n = days[q.level] * math.ceil(q.rank / 2)}
end

-- The attacking hero becomes eligible at level ten.
local function champion(q: G.Value): G.Term
    local percent = math.min(25, 11 + (q.level - 10) // 3)
    return {op = "add", n = 100 * percent}
end

-- Each point of encounter difficulty grants one percent more battle
-- experience and one percentage point toward a separate prize.
local function experience(q: G.Value): G.Term
    return {op = "baseRate", n = 100 * q.level}
end

local function treasure(q: G.Value): G.Term
    return {op = "add", n = 100 * q.level}
end

local function formula(value: (G.Value, nil) -> G.Decision<G.Term>?): G.Rule
    return {initial = nil, value = value}
end

return table.freeze({
    reinforcements = formula(reinforcements), capacity = formula(capacity),
    training = formula(training), champion = formula(champion),
    experience = formula(experience), treasure = formula(treasure),
})
