--!strict
local C = require("../api/catalog")
local G = require("../api/game")
local Id = require("../api/ids")
local Draw = require("./world_draws")
local Laws = require("./laws")

-- Difficulties from Easy to Impossible. A computer uses the Normal odds.
local setbacks = {2400, 3000, 3900, 4800, 6000}
local function setback(q: G.Value): G.Term
    local difficulty: C.Difficulty = if q.rank == Draw.owner.computer then C.difficulty.normal
        else math.clamp(q.level, C.difficulty.easy, C.difficulty.impossible)
    return {op = "add", n = setbacks[difficulty + 1]}
end

-- A percentile roll varies weekly growth by up to 40% in either direction.
-- Round the size of the change toward zero for both increases and decreases.
local function variation(q: G.Value): G.Term
    local shift = q.rank - 5000
    local count = q.base * math.abs(shift) * 40 // (5000 * 100)
    return {op = "add", n = if shift < 0 then -count else count}
end

-- The mine's three groups draw between one and two times these minima.
local guardScale = {20000, 40000, 80000}
local function mine(q: G.Value): G.Term
    return {op = "scale", n = guardScale[q.rank]}
end

-- The same Utopia level supplies the purse and all four dragon stacks.
type Court = {gold: number, guards: {read [Id.Creature]: number?}}
local courts: {Court} = {
    {gold = 25000, guards = {blackDragon = 3, goldDragon = 3, redDragon = 6, greenDragon = 6}},
    {gold = 45000, guards = {darknessDragon = 2, diamondDragon = 2, blackDragon = 4, goldDragon = 4}},
    {gold = 70000, guards = {dracolich = 2, bloodDragon = 4, ghostDragon = 6, boneDragon = 8}},
    {gold = 100000, guards = {azureDragon = 1, crystalDragon = 2, rustDragon = 3, faerieDragon = 4}},
}
local function courtGuards(q: G.Value): G.Term
    local dragon = q.creature
    return {op = "add", n = if dragon then (courts[q.level].guards[dragon] or 0) else 0}
end
local function courtGold(q: G.Value): G.Term
    return {op = "add", n = courts[q.level].gold}
end

-- Regular treasure keeps its original value outside these two weight bands.
local chests = {{weight = 800, gold = 2500}, {weight = 200, gold = 3000}}
local function richChance(q: G.Value): G.Term
    return {op = "add", n = chests[q.rank].weight}
end
local function richGold(q: G.Value): G.Term
    return {op = "add", n = chests[q.rank].gold}
end

-- An unguarded scroll can become a pile, one of three gold chests or
-- an artifact chest. Its last gold value is a fallback for an empty pool.
local scrolls = {
    {weight = 5000, gold = 500}, -- add to the pile's 0..500 roll
    {weight = 1600, gold = 1000},
    {weight = 1600, gold = 1500},
    {weight = 1550, gold = 2000},
    {weight = 250, gold = 2000},
}
local function scrollChance(q: G.Value): G.Term
    return {op = "add", n = scrolls[q.rank].weight}
end
local function scrollGold(q: G.Value): G.Term
    return {op = "add", n = scrolls[q.rank].gold}
end

-- No rank caps repeated rare drops. The others give the spacing
-- between Commander items, relics, major items, minor items and sets.
local spacing = {5, 5, 8, 10, 5}
local function relicLimit(q: G.Value): G.Term
    return {op = "add", n = if q.rank == 0 then 2 else spacing[q.rank]}
end

-- A Gorynych attracts Trolls but does not join a Troll's dwelling.
local stock: {read [Id.Creature]: number?} = {
    halfling = 15, peasant = 25, boar = 8, nomad = 7, rogue = 8, mummy = 7, werewolf = 4,
    sharpshooter = 4, arcticSharpshooter = 3, lavaSharpshooter = 3,
    enchanter = 2, sorceress = 2, warZealot = 2, hellSteed = 2, nightmare = 2, troll = 3,
}
local function guests(q: G.Value): G.Term
    local guest = q.creature
    return {op = "add", n = if guest then (stock[guest] or 0) else 0}
end

-- The overall share is capped before considering individual creatures.
-- Dracoliches use a separate
-- draw among promoted Ghost Dragons.
local recruits: {read [Id.Creature]: number?} = {
    santaGremlin = 500, sylvanCentaur = 700,
    fireMessenger = 300, earthMessenger = 300, airMessenger = 300, waterMessenger = 300,
    warZealot = 300, arcticSharpshooter = 300, lavaSharpshooter = 300, werewolf = 700,
    nightmare = 800, gorynych = 800, hellSteed = 800, sorceress = 700, dracolich = 3333,
}
local function wilderness(q: G.Value): G.Term
    local unit = q.creature
    return {op = "add", n = if unit then (recruits[unit] or 0) else 5000}
end
local function promoted(q: G.Value): G.Term
    return {op = "scale", n = if q.rank == Draw.promotion.half then 5000 else 2500}
end

-- The charter seeds an additional dwelling slot.
-- Marching stacks grow by 4% daily without reducing an oversized army.
local function growth(q: G.Value): G.Term
    local room = math.max(0, 100000 - q.base)
    return {op = "add", n = if q.rank == Laws.growth.dwelling then 12 else math.min(room, q.base * 4 // 100)}
end

-- Human visitors face more raids and earn higher-tier gifts sooner.
local function ambush(q: G.Value): G.Term
    return {op = "add", n = if q.rank == Draw.owner.computer then 156 else 625}
end
local function gift(q: G.Value): G.Term
    local step = if q.rank == Draw.owner.computer then 12 else 6
    return {op = "add", n = 1 + q.level // step}
end
-- Raider numbers use the map week and hero level. Their purse uses
-- the number of Rogues actually sent to battle.
local function raiders(q: G.Value): G.Term
    return {op = "add", n = 10 * (q.rank + q.level)}
end
local function stolen(q: G.Value): G.Term
    return {op = "add", n = 300 + 10 * q.quantity}
end

local function formula(fn: (G.Value, nil) -> G.Term): G.Rule
    return {initial = nil, value = fn}
end
return table.freeze({
    setback = formula(setback),
    variation = formula(variation), mine = formula(mine), guests = formula(guests),
    courtGuards = formula(courtGuards), courtGold = formula(courtGold),
    richChance = formula(richChance), richGold = formula(richGold),
    scrollChance = formula(scrollChance), scrollGold = formula(scrollGold),
    relicLimit = formula(relicLimit), wilderness = formula(wilderness), promoted = formula(promoted),
    growth = formula(growth), ambush = formula(ambush), gift = formula(gift),
    raiders = formula(raiders), stolen = formula(stolen),
})
