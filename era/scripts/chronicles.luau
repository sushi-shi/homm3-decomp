--!strict
--@option -
-- WoG, HC1.erm to HC8.erm in the folder of each of the 58 scenarios: Tarnum's
-- small and large portrait. The scripts also set option 5 to 2, which lets the
-- WoG scripts run in the campaign without a question. Here they always do.
local api = require("./api")

type Campaign = { hero: number, prefix: string, maps: number }
local portraits: { [string]: Campaign } = {
    ["hc1 - warlords of the wasteland"] = { hero = 102, prefix = "TarnumW", maps = 8 },
    ["hc2 - conquest of the underworld"] = { hero = 6, prefix = "TarnumU", maps = 8 },
    ["hc3 - masters of the elements"] = { hero = 147, prefix = "TarnumE", maps = 8 },
    ["hc4 - clash of the dragons"] = { hero = 148, prefix = "TarnumC", maps = 8 },
    ["hc5 - the world tree"] = { hero = 102, prefix = "TarnumW", maps = 5 },
    ["hc6 - the fiery moon"] = { hero = 102, prefix = "TarnumW", maps = 5 },
    ["hc7 - revolt of the beastmasters"] = { hero = 112, prefix = "TarnumB", maps = 8 },
    ["hc8 - the sword of frost"] = { hero = 151, prefix = "TarnumF", maps = 8 },
}

local function setup(event: api.Scenario, result: api.ScenarioResult)
    local name = string.lower(event.campaign):gsub("%.h3c$", "")
    local entry = portraits[name]
    if entry and event.scenario >= 1 and event.scenario <= entry.maps then
        result.portrait = entry.hero
        result.portraitSmall = entry.prefix .. "S.pcx"
        result.portraitLarge = entry.prefix .. "L.pcx"
    end
end

return { onScenario = setup }
