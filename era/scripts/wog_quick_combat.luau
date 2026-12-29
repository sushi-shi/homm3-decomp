--!strict
--@option ?
local api = require("./api")

local function prompt(e: api.BattlePrepare, r: api.BattlePrepareResult)
    if e.stage == "route" and e.show and (e.leftHuman or e.rightHuman) then
        r.mode, r.prompt = "confirm", "Resolve this battle with Quick Combat?"
    end
end

return { onBattlePrepare = api.at(470, prompt) }
