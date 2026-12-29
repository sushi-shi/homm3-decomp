--!strict
local api = require("./api")

local function sheet(_: api.HeroSheet, r: api.HeroSheetResult)
    if r.slots[0].skill == 0 then r.slots[0].label = "Pathfinder" end
end

local function command(e: api.HeroCommand, r: api.HeroCommandResult)
    if e.control ~= "primary" or e.slot < 2 or not e.shift or not e.down or e.right then return end
    r.amount, r.price = 1, 150
    if e.phase == "start" then
        r.action, r.prompt = "confirm", "Attend school?"
    elseif e.phase == "accept" then
        r.action, r.prompt, r.title = "input", "How many lessons?", "School"
    else
        r.action = "improve"
        if e.slot == 3 then r.price = 1 end
    end
end

local function level(e: api.HeroLevel, r: api.HeroLevelResult)
    if e.phase == "prepare" and e.primary == 0 and e.options[0] == -2 then
        r.action, r.primary = "prepare", 2
        r.options[0], r.options[1] = 0, 1
    elseif e.phase == "prepare" and e.primary == 1 and e.options[0] == 1 and e.options[1] == 0 then
        r.action, r.primary = "prepare", 3
        r.options[0], r.options[1] = e.options[0], e.options[1]
    end
end

return { onHeroSheet = api.at(-200, sheet), onHeroCommand = api.at(450, command), onHeroLevel = api.at(450, level) }
