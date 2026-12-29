--!strict
--@option 728
-- ERA Scripts 728. Setting a land speed enables transfers of the last stack.
local api = require("./api")

local function setup(_e: api.Scenario, r: api.ScenarioResult)
    r.unarmedSpeed = 3
end

local function route(e: api.BattlePrepare, r: api.BattlePrepareResult)
    if e.stage == "route" and e.attacker >= 0 and e.armies and not (e.leftTroops and e.rightTroops) then
        r.shortcut = true
    end
end

return { onScenario = setup, onBattlePrepare = api.at(450, route) }
