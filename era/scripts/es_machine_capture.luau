--!strict
--@option 737
-- ERA Scripts 737
local api = require("./api")
local say = require("./text_es737").say
local artifact = require("./ids").artifact

local function setup(_e: api.Scenario, r: api.ScenarioResult)
    r.captureMachines = true
end

-- 43–68. Only the hero window receives this click. A held item is
-- unrelated to the machine being discarded and stays on the cursor.
local function click(e: api.HeroCommand, r: api.HeroCommandResult)
    if e.view ~= "hero" or e.control ~= "artifact" or not e.down or e.right or not e.ctrl or e.alt or e.shift
        or e.owner < 0 or e.owner ~= e.viewer or e.phase == "input" then return end
    local item = e.artifact
    if item.packed or item.machines == 0 or e.slot < 13 or e.slot > 15
        or item.item ~= artifact.ballista + e.slot - 13 then return end
    r.use.slot, r.use.gain, r.use.amount = e.slot, "discard", item.machines
    if e.phase == "start" then
        r.action, r.prompt = "confirm", say("es.737.heroScr")
    else
        r.action = "consumeItem"
    end
end

return { onScenario = setup, onHeroCommand = api.at(500, click) }
