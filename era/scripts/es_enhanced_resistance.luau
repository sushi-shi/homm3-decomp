--!strict
-- ERA Scripts 777. The reduction depends on base damage before creature resistance.
local api = require("./api")
local ids = require("./ids")
local text = require("./english").es777

local function rules(_e: api.Scenario, r: api.ScenarioResult)
    r.expertResistance = 15
end

local function damage(e: api.MagicDamage, r: api.MagicDamageResult)
    if not e.target then return end
    local rank = e.resistance
    if e.resistant then rank += 1 end
    if e.garniture then rank += 1 end
    if e.surcoat then rank += 2 end
    if e.boots then rank += 3 end
    r.damage = math.max(0, r.damage - rank * 5 * e.base // 100)
end

local function describe(e: api.Description, r: api.DescriptionResult)
    local percent = 0
    if e.kind == "skill" and e.id == ids.skill.resistance and e.rank > 0 then
        percent = e.rank * 5
        if e.rank == 3 then r.text = string.gsub(r.text, "20", "15", 1) end
    elseif e.kind == "specialty" and e.ability == 0 and e.subject == ids.skill.resistance then
        r.text = text.spec
    elseif e.kind == "artifact" then
        if e.id == ids.artifact.garnitureOfInterference then percent = 5 end
        if e.id == ids.artifact.surcoatOfCounterpoise then percent = 10 end
        if e.id == ids.artifact.bootsOfPolarity then percent = 15 end
    end
    if percent > 0 then
        r.text ..= (string.gsub(text.desc, "@percent@", tostring(percent)))
    end
end

return { onScenario = rules, onMagicDamage = damage, onDescription = describe }
