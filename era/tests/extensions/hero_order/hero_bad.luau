--!strict
local api = require("./api")

local function sheet(e: api.HeroSheet, r: api.HeroSheetResult)
    if e.view == "hero" then
        r.slots[0].skill = r.slots[1].skill
        r.slots[0].label = "Duplicate"
    elseif e.view == "preview" then
        r.slots[0].rank = 5
    elseif e.view == "level" and e.offers == 1 then
        r.slots[0].rank = 1
        r.primary = "An illegal downgrade"
    end
end

local function change(e: api.HeroCommand, r: api.HeroCommandResult)
    if e.control == "primary" and e.slot == 1 then
        r.action, r.prompt, r.amount, r.price = "confirm", "Too expensive", 1, e.credit + 1
    end
end

local function level(e: api.HeroLevel, r: api.HeroLevelResult)
    if e.phase == "prepare" and e.primary == 0 then
        r.action, r.primary, r.gains[2] = "prepare", 3, 1
        r.options[0], r.options[1] = 0, 0
    elseif e.phase == "prepare" and e.primary == 1 then
        r.action, r.options[0], r.options[1] = "prepare", -1, 0
    elseif e.phase == "prepare" and e.primary == 2 then
        r.action, r.primary = "prepare", 1
        r.options[0], r.options[1] = 1, 0
    elseif e.phase == "prepare" and e.primary == 3 then
        r.action, r.primary, r.options[0] = "choices", 0, 3
    elseif e.phase == "award" and e.setup then
        r.action, r.credit, r.gains[0] = "grant", 100, 1
    end
end

return { onHeroSheet = api.at(-150, sheet), onHeroCommand = api.at(600, change), onHeroLevel = api.at(600, level) }
