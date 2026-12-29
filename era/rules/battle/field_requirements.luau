--!strict
local E = require("../api/events")
local C = require("../api/catalog")
local c = C.creature

-- A strategic estimate has no activations, spell targets or special orders.
-- Either side can require the tactical engine even in a computer battle.
local function monsters(e: E.BattleSimulation, r: E.BattleSimulationResult)
    if e.army then r.tactical = true end
end

local function stare(e: E.BattleSimulation, r: E.BattleSimulationResult)
    if e.troops[c.mightyGorgon] > 0 then r.tactical = true end
end

local function sacrifice(e: E.BattleSimulation, r: E.BattleSimulationResult)
    if e.troops[c.archDevil] > 0 or e.troops[c.hellBaron] > 0 then r.tactical = true end
end

local function intercept(e: E.BattleSimulation, r: E.BattleSimulationResult)
    if e.troops[c.warZealot] > 0 then r.tactical = true end
end

local function transform(e: E.BattleSimulation, r: E.BattleSimulationResult)
    if e.troops[c.earthMessenger] > 0 then r.tactical = true end
end

local function pierce(e: E.BattleSimulation, r: E.BattleSimulationResult)
    if e.troops[c.archer] > 0 or e.troops[c.marksman] > 0 then r.tactical = true end
end

return table.freeze({
    monsters = monsters,
    stare = stare,
    sacrifice = sacrifice,
    intercept = intercept,
    transform = transform,
    pierce = pierce,
})
