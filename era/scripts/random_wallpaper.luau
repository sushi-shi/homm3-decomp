--!strict
--@option always
-- Random wallpaper by Suft. The menus, the window with the scenarios and the loading picture
-- show other pictures by chance, and the menus have the logo of ERA. A new choice is made when
-- the game starts, when a map begins and when a saved game is loaded.
local api = require("./api")

local function setup(_event: api.Scenario, rules: api.ScenarioResult)
    rules.wallpapers = true
end

return { onScenario = setup }
