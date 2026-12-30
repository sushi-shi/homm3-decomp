--!strict
local G = require("../api/game")

-- Attached to the prepared encounter, the living battlefield site or an equipped item.
-- The attachment supplies rank and the formation anchor. Placement stays native.
local function scorpions(f: G.Field): G.Step<nil, G.Opening>?
    if f.round > 3 then return nil end
    return {effects = {{op = "summon", id = "scorpicore", count = 1 + f.rank}}}
end

-- Granted to eligible one-hex moves only. A granted order cannot grant another.
local function pivot(a: G.Action): G.Step<nil, G.After>?
    if a.distance ~= 1 then return nil end
    return {effects = {{op = "act", id = "shot"}}}
end

local function pursuit(a: G.Action): G.Step<nil, G.After>?
    if a.kills == 0 then return nil end
    return {effects = {{op = "act", id = "pursue"}}}
end

local nest: G.Rule = {initial = nil, round = scorpions}
local maneuver: G.Rule = {initial = nil, acted = pivot}
local cutthroat: G.Rule = {initial = nil, acted = pursuit}
return table.freeze({nest = nest, maneuver = maneuver, cutthroat = cutthroat})
