--!strict
local G = require("../api/game")
local Id = require("../api/ids")
local chance = require("./chance")

-- Each contact owns its victim. Native eligibility filters immune stacks
-- before a branch can spend a draw or disable a response.
local function affliction(id: Id.Condition, percent: number): G.Rule
    local outcome: G.Step<nil, G.Contact> = {effects = {{op = "apply", to = "target", id = id}}}
    local function strike(h: G.Hit): G.Plan<nil, G.Contact>?
        if h.targetHP == 0 or h.lostHP <= 0 then return nil end
        return chance(percent, outcome, nil)
    end
    return {initial = nil, hit = strike}
end

return table.freeze({
    chill = affliction("paralyzed", 10),
    paralyze = affliction("paralyzed", 20),
    poison = affliction("poison", 20),
    petrify = affliction("petrified", 20),
})
