--!strict
local G = require("../api/game")
local Id = require("../api/ids")

-- Retired troops work for their kingdom permanently. Keep enough income
-- information to show a receipt before accepting an irreversible retirement.
type Workforce = {read wages: number}
local function employ(q: G.Use<Id.Creature>, team: Workforce): G.Step<Workforce, G.World>?
    if not q.hero or q.hero.town then return nil end
    local rate = if q.choice == "peasant" then 5 else 1
    local nextPay = team.wages + rate * q.quantity
    if nextPay > 1000000 then return nil end
    return {save = {wages = nextPay}}
end

local function income(_: G.Day, team: Workforce): G.Step<Workforce, G.World>?
    if team.wages == 0 then return nil end
    return {effects = {{op = "resource", id = "gold", delta = team.wages}}}
end

local workers: G.Rule<Workforce, Id.Creature> = {initial = {wages = 0}, use = employ, dawn = income}
return workers
