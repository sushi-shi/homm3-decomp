--!strict
-- The attachment owns this allowance for the attacking side and affected stack
-- until the round ends. Every eligible group with this ability uses the same one.
local G = require("../api/game")
local chance = require("./chance")

type Attempt = "ready" | "used"
local function disturb(h: G.Hit, attempt: Attempt): G.Plan<Attempt,G.Contact>?
    if h.targetHP == 0 or attempt == "used" then return nil end
    local success: G.Step<Attempt,G.Contact> = {
        save = "used", effects = {{op = "apply", to = "target", id = "berserk"}},
    }
    local miss: G.Step<Attempt,G.Contact> = {save = "used"}
    return chance(20, success, miss)
end

local flies: G.Rule<Attempt> = {initial = "ready", hit = disturb}
return table.freeze({flies = flies})
