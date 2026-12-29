--!strict
--@setting 2
--@script 78
--@option 229=setting
-- WoG 229. How fast the armies of the AI learn. Setting 7 opens the custom
-- rates menu, initially filled from the profile or the map's difficulty.
local api = require("./api")
local box = require("./box")
local say = require("./text_wog_78").say

local function selected(old: number, stored: number): number
    return if stored >= 1 and stored <= 10001 then stored - 1 else old
end

local function rates(e: api.TrainingRates, r: api.TrainingRatesResult, setting: number)
    -- Line 502. Zero leaves the difficulty table alone.
    if setting == 7 then
        local policy = r.rates
        r.custom = api.profile.es_battle_experience ~= nil
        policy.army = selected(policy.army, e.saved[0])
        policy.garrison = selected(policy.garrison, e.saved[1])
        policy.base = selected(policy.base, e.saved[2])
        policy.human = selected(policy.human, e.saved[3])
        return
    end
    if setting <= 0 or setting > 7 then return end
    r.rates.army = (setting - 1) * 100
    if setting == 2 then
        r.rates.garrison, r.rates.base = 10, 50
    else
        r.rates.garrison = math.clamp((setting - 2) * 25, 0, 100)
        r.rates.base = math.clamp((setting - 2) * 100, 0, 400)
    end
end

-- 78 wog - wogify.erm, lines 408-485. Selecting a rate reopens this
-- menu with that row marked, even after an empty or out-of-range answer.
local function menu(e: api.TrainingMenu, r: api.TrainingMenuResult)
    local rows = {}
    local nl = say("wog.endl")
    for i = 0, 3 do
        local key = "wog.229.items." .. i .. "."
        local name = say(key .. "name")
        local current = say(key .. "current", {value=e.values[i]})
        rows[i+1] = name .. "          " .. current
        r.prompts[i] = name .. nl .. current .. nl .. say(key .. "inputNote")
    end
    rows[5] = say("wog.229.apply")
    box.radio(r.box, say("wog.229.title"), rows, e.last)
    r.title, r.wrong = say("wog.229.inputText"), say("wog.229.wrongInput")
end

return {onTrainingRates = api.at(-100, rates), onTrainingMenu = menu}
