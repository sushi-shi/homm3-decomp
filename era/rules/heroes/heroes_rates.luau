--!strict
local C = require("../api/catalog")
local G = require("../api/game")

local expert = C.mastery.expert

local function add(amount: number): G.Term
    return {op = "add", n = amount}
end

-- Each level creates one teaching balance. A meeting spends it only in
-- whole lessons at the tutor's current Scholar rank.
local function credit(q: G.Value): G.Term
    return add(25 * q.rank * q.level)
end

local function lesson(q: G.Value): G.Term
    return add(q.rank)
end

-- Eagle Eye and Scholar share this ceiling. The game also checks Wisdom,
-- the map's spell pool and the pupil's actual spellbook.
local function spellLimit(q: G.Value): G.Term
    return add(q.rank + 1)
end

local function research(q: G.Value): G.Term
    return add(3000 + 1000 * math.min(q.rank, expert))
end

local function learning(q: G.Value): G.Term
    return add(500 + 1500 * math.min(q.rank, expert))
end

-- A specialist counts as one additional rank for boarding and landing.
local function boarding(q: G.Value): G.Term
    return add(-100 * q.rank)
end

-- Rarity runs from treasure to relic. Learning modifies the experience
-- before any difficulty adjustment for computer heroes.
local experience = table.freeze({500, 750, 1500, 3000})
local function sacrifice(q: G.Value): G.Term
    return add(experience[q.level] * (20 + q.rank) // 20)
end

local function scrollMana(q: G.Value): G.Term
    return add(15 * q.level)
end

local function tuition(q: G.Value): G.Term
    local gold = 5 * q.base * q.base
    return add(gold - q.base)
end

-- With creature specialists the rest of the level points go to Defense.
local function attack(q: G.Value): G.Term
    return add((q.level + 1) // 2)
end

-- The alternative troop specialty uses the creature's one-based tier for
-- damage and the hero's level for the extra share of base health.
local function damage(q: G.Value): G.Term
    return add(if q.rank == 7 then 10 else q.rank)
end

local function health(q: G.Value): G.Term
    return {op = "scale", n = 1200 + 300 * q.level}
end

local function combatMana(q: G.Value): G.Term
    return add(9 + 3 * q.level)
end

local function formula(fn: (G.Value, nil) -> G.Term?): G.Rule
    return {initial = nil, value = fn}
end

return table.freeze({
    credit = formula(credit), lesson = formula(lesson),
    spellLimit = formula(spellLimit), research = formula(research), learning = formula(learning),
    boarding = formula(boarding), sacrifice = formula(sacrifice),
    scrollMana = formula(scrollMana), tuition = formula(tuition),
    attack = formula(attack), damage = formula(damage),
    health = formula(health), combatMana = formula(combatMana),
})
