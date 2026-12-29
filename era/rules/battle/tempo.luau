--!strict
local G = require("../api/game")

-- Attached to actions of a specific demon. One condition carries both changes.
local function rage(_: G.Action): G.Step<nil,G.After>
    return {effects = {{op = "apply", to = "self", id = "enraged"}}}
end

-- A mounted officer remembers distance across its own completed movements.
local function march(a: G.Action): G.Step<number,G.After>?
    if a.distance == 0 then return nil end
    return {save = math.min(a.distance, 30)}
end
local function momentum(q: G.Value, last: number): G.Term?
    if last == 0 then return nil end
    return {op = "baseRate", n = last * math.clamp(q.rank,1,5) * 100}
end

local demon: G.Rule = {initial = nil, acted = rage}
local officer: G.Rule<number> = {initial = 0, acted = march, value = momentum}
return table.freeze({demon = demon, officer = officer})
