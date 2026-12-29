--!strict
-- ERA Scripts 776
local api = require("./api")
local ids = require("./ids")
local text = require("./english").es776
local ranks = { "Basic", "Advanced", "Expert" }

local function rules(_e: api.Scenario, r: api.ScenarioResult)
    r.disableEagleEye = true
end

local function power(e: api.Suppression, r: api.SuppressionResult)
    r.power = e.mastery
    if e.specialist then r.power += 1 end
    if e.bird then r.power += 1 end
    if e.watchman then r.power += 1 end
    if e.emblem then r.power += 2 end
end

local function detail(rank: number): string
    return (string.gsub(text.desc, "@lv@", tostring(rank))) .. text.neutralized
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.id == ids.skill.eagleEye then
        r.text = if e.rank == 0 then text.name else ranks[e.rank] .. " " .. text.name .. detail(e.rank)
    elseif e.kind == "specialty" and e.ability == 0 and e.subject == ids.skill.eagleEye then
        r.text = text.spec
    elseif e.kind == "artifact" and e.id >= ids.artifact.birdOfPerception and e.id <= ids.artifact.emblemOfCognizance then
        local title = string.match(r.text, "^%b{}") or ""
        r.text = title .. detail(if e.id == ids.artifact.emblemOfCognizance then 2 else 1) .. "." .. text.suppArt
    end
end

return { onScenario = rules, onSuppression = power, onDescription = describe }
