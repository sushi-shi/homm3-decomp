--!strict
-- ERA Scripts 794 by Archer30 and Algor.
local api = require("./api")

local function selectPlayers(_e: api.Scenario, r: api.ScenarioResult)
    r.chooseVisibility = true
end

local function defaults(e: api.NewGame, r: api.NewGameResult)
    for id, player in e.players do
        r.reveal[id] = player.occupied and player.human
    end
end

return { onScenario = selectPlayers, onNewGame = defaults }
