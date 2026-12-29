--!strict
local E = require("../api/events")
local Combat = require("../api/combat")
local C = require("../api/catalog")
local c = C.creature

-- A strategic estimate has no activations, spell targets or special orders.
-- Either side can require the tactical engine even in a computer battle.
local function monsters(_: E.BattleWeighed, r: E.BattleWeighedResult)
    r.tactical = true
end

return table.freeze({
    monsters = monsters,
    intercept = Combat.tactical({c.warZealot}),
    transform = Combat.tactical({c.earthMessenger}),
    pierce = Combat.tactical({c.archer, c.marksman}),
})
