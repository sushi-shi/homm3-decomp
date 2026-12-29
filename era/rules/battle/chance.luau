--!strict
-- A pack helper. A forecast returns both alternatives. It never takes a draw.
local G = require("../api/game")
local function chance<T>(percent: number, whenTrue: T, whenFalse: T?): G.Decision<T>?
    if percent <= 0 then return whenFalse end
    if percent >= 100 then return whenTrue end
    local branches: {G.Weighted<T>} = {
        {weight = percent, value = whenTrue},
        {weight = 100 - percent, value = whenFalse},
    }
    return {draw = branches}
end
return chance
