--!strict
local G = require("../api/game")

local function monday(q: G.Day): G.Gear?
    if q.day <= 1 or (q.day - 1) % 7 ~= 0 or not q.hero then return nil end
    return q.hero.worn
end

-- The axe attaches the rule once. Wearing duplicates cannot complete
-- the suit in place of a missing piece or generate a second company.
local function foresters(q: G.Day): G.Step<nil, G.World>?
    local w = monday(q)
    if not w or not w.shieldOfTheDwarvenLords or not w.breastplateOfPetrifiedWood
        or not w.helmOfTheAlabasterUnicorn then return nil end
    return {effects = {
        {op = "recruit", id = "warUnicorn", count = 1},
        {op = "recruit", id = "dendroidSoldier", count = 2},
        {op = "recruit", id = "battleDwarf", count = 4},
        {op = "recruit", id = "centaurCaptain", count = 8},
    }}
end

local function experience(q: G.Day): G.Step<nil, G.World>?
    local w = monday(q)
    if not w then return nil end
    return {effects = {{op = "advance", id = "experience", amount = if w.surcoatOfCounterpoise then 2000 else 1000}}}
end

local function knowledge(q: G.Day): G.Step<nil, G.World>?
    local w = monday(q)
    if not w then return nil end
    return {effects = {{op = "advance", id = "knowledge", amount = if w.surcoatOfCounterpoise then 2 else 1}}}
end

local forest: G.Rule = {initial = nil, dawn = foresters}
local recall: G.Rule = {initial = nil, dawn = experience}
local dispassion: G.Rule = {initial = nil, dawn = knowledge}
return table.freeze({forest = forest, recall = recall, dispassion = dispassion})
