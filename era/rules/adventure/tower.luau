--!strict
local G = require("../api/game")

type Lesson = "attack" | "defense" | "damage" | "health" | "speed" | "growth" | "shots" | "charges" | "ability"

-- The wizard charges seven gems for every ritual. The quoted bill already
-- covers repeat lessons and any Mithril required for this creature.
local fees: {[Lesson]: G.Resource?} = {
    attack = {op="resource", id="sulfur", delta=-15},
    defense = {op="resource", id="ore", delta=-30},
    damage = {op="resource", id="gems", delta=-25},
    health = {op="resource", id="crystal", delta=-25},
    speed = {op="resource", id="mercury", delta=-20},
    growth = {op="resource", id="wood", delta=-75},
    shots = {op="resource", id="gold", delta=-1000},
}

local function teach(q: G.Use<Lesson>): G.Step<nil, G.World>
    local fee = fees[q.choice]
    if fee then return {effects={fee}} end
    return {}
end

local tower: G.Rule<nil, Lesson> = {initial=nil, use=teach}
return tower
