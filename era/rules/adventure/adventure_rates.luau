--!strict
local G = require("../api/game")

-- Dwellings quote per hundred gold. Difficulty level runs from Easy (0)
-- to Impossible (4). The visitor's bargaining discount follows the quote.
local function training(q: G.Value): G.Term
    return {op = "baseRate", n = 1000 * (q.level - 1)}
end

-- A Scholar starts with the fee for one lesson. Secondary skills use the
-- current mastery rank, spells their level. Both are zero for primary skills.
local function tuition(q: G.Value): G.Term
    local lessons = if q.level > 0 then q.level * q.level else q.rank + 1
    return {op = "scale", n = 10000 * lessons}
end

-- Spellbook capacity drops by one every two spell levels.
local function pages(q: G.Value): G.Term
    return {op = "add", n = -((q.level - 1) // 2)}
end

-- The guardian gains one progression rank per map day. Its level is
-- the map difficulty, so on Easy its strength stays at the base.
local function guardian(q: G.Value): G.Term
    return {op = "add", n = q.rank * q.level}
end

-- The chest's prize rank includes the Hermit's wealth bonus.
local function purse(q: G.Value): G.Term
    return {op = "add", n = 500 * q.rank}
end

-- Spell points depend on the rolled scroll level even when the map bans
-- all spells of that level or the hero has no room for a scroll.
local function mana(q: G.Value): G.Term
    return {op = "add", n = 30 * q.level}
end

local function formula(fn: (G.Value, nil) -> G.Term): G.Rule
    return {initial = nil, value = fn}
end
return table.freeze({
    training = formula(training), tuition = formula(tuition),
    pages = formula(pages), guardian = formula(guardian),
    purse = formula(purse), mana = formula(mana),
})
