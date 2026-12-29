--!strict
local G = require("../api/game")

-- Attached to the prepared encounter, the living battlefield site or an equipped item.
-- The attachment supplies rank and the formation anchor. Placement stays native.
local function scorpions(f: G.Field): G.Step<nil, G.Opening>?
    if f.round > 3 then return nil end
    return {effects = {{op = "summon", id = "scorpicore", count = 1 + f.rank}}}
end

local function graves(f: G.Field): G.Step<nil, G.Opening>?
    if f.round < 2 or f.round > 5 then return nil end
    return {effects = {{op = "summon", id = "ghost", count = 30}}}
end

local function ambush(_: G.Field): G.Step<nil, G.Opening>
    return {effects = {{op = "apply", to = "target", id = "petrified"}}}
end

local function rescue(f: G.Field): G.Step<nil, G.Opening>?
    if f.round ~= 2 then return nil end
    return {effects = {{op = "summon", id = "crusader", count = 30}}}
end

local function volley(_: G.Field): G.Step<nil, G.Opening>
    return {effects = {{op = "act", id = "shot"}}}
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
local crypt: G.Rule = {initial = nil, round = graves}
local basilisks: G.Rule = {initial = nil, deploy = ambush, round = rescue}
local ballista: G.Rule = {initial = nil, deploy = volley}
local maneuver: G.Rule = {initial = nil, acted = pivot}
local cutthroat: G.Rule = {initial = nil, acted = pursuit}
return table.freeze({nest = nest, crypt = crypt, basilisks = basilisks, ballista = ballista,
    maneuver = maneuver, cutthroat = cutthroat})
