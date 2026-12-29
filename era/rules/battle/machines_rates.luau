--!strict
local G = require("../api/game")

-- A specialist adds one point to the three machine proficiencies.
-- The same labor rate scales the gold bill and movement spent.
local function repair(q: G.Value): G.Term
    return {op = "scale", n = 22000 - 2000 * math.min(10, q.rank)}
end

-- Ballista damage and tent healing start at 100% on a new machine.
local function efficiency(q: G.Value): G.Term
    return {op = "add", n = 20 * (q.level - 1 + q.rank)}
end

-- A workshop Catapult gains durability with its hero and Ballistics.
local function catapult(q: G.Value): G.Term
    local training = if q.rank > 0 then 1 + q.rank * q.rank else 0
    return {op = "add", n = 50 * (q.level + training)}
end

-- The field battery's chance per hero level is in basis points.
local function critical(q: G.Value): G.Term
    return {op = "add", n = math.min(7500, q.base * q.level) - q.base}
end

-- First Aid specialists raise both ends of each tent's healing range.
local function specialist(q: G.Value): G.Term
    return {op = "add", n = 2 * q.level}
end

local labor: G.Rule = {initial = nil, value = repair}
local strength: G.Rule = {initial = nil, value = efficiency}
local health: G.Rule = {initial = nil, value = catapult}
local crush: G.Rule = {initial = nil, value = critical}
local treatment: G.Rule = {initial = nil, value = specialist}
return table.freeze({repair = labor, efficiency = strength, catapult = health,
    critical = crush, specialist = treatment})
