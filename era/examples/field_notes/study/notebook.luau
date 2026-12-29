--!strict
local G = require("../api/game")

local point: G.Advance = {op = "advance", id = "practice", amount = 1}

local function cast(_: G.Action, graduated: boolean): G.Step<boolean, G.After>?
    if graduated then return nil end
    return {effects = {point}}
end

local function study(_: G.Use<nil>, graduated: boolean): G.Step<boolean, G.World>?
    if graduated then return nil end
    return {effects = {
        {op = "pool", id = "mana", delta = -10},
        {op = "pool", id = "movement", delta = -100},
        point,
    }}
end

local function graduate(progress: G.Gain, graduated: boolean): G.Step<boolean, G.Advance>?
    if graduated or progress.before >= 5 or progress.after < 5 then return nil end
    return {save = true, effects = {{op = "advance", id = "knowledge", amount = 1}}}
end

local notebook: G.Rule<boolean> = {initial = false, acted = cast, use = study, gain = graduate}
return table.freeze(notebook)
