--!strict
local G = require("../api/game")

type Tier = "first" | "second" | "third"

local function refill(q: G.Use<Tier>): G.Step<nil, G.World>?
    local hero = q.hero
    if not hero or hero.mana >= hero.maxMana then return nil end
    local points = if q.choice == "first" then 5 elseif q.choice == "second" then 10 else 15
    local amount = math.min(points, hero.maxMana - hero.mana)
    return {effects = {{op = "pool", id = "mana", delta = amount}}}
end

local shrine: G.Rule<nil, Tier> = {initial = nil, use = refill}
return table.freeze(shrine)
