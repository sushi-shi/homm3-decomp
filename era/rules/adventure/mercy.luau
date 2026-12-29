--!strict
local G = require("../api/game")

-- The encounter receipt already includes the hero's Learning bonus.
local function release(q: G.Result): G.Step<nil, G.Award>?
    if q.outcome ~= "peace" or not q.hero then return nil end
    local xp = q.experience * (5 - q.difficulty) // 5
    if xp < 1 then return nil end
    return {effects = {{op = "advance", id = "experience", amount = xp}}}
end

local rule: G.Rule = {initial = nil, result = release}
return rule
