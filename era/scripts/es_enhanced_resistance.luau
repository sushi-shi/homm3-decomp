--!strict
--@option 777
-- ERA Scripts 777. The reduction depends on base damage before creature resistance.
local api = require("./api")
local ids = require("./ids")
local say = require("./text_es777").say

local function rules(_e: api.Scenario, r: api.ScenarioResult)
    r.expertResistance = 15
end

local equipment = require("./battle_damage").equipment
local bonuses: {[number]: number} = {
    [ids.artifact.garnitureOfInterference] = 5,
    [ids.artifact.surcoatOfCounterpoise] = 10,
    [ids.artifact.bootsOfPolarity] = 15,
}

local function damage(e: api.BattleDamage | api.BattleEstimate, r: {damage: number})
    if e.hit.step ~= "magic" then return end
    local h = e.hit.guard
    if h.hero < 0 then return end
    local percent = 5 * h.skills[ids.skill.resistance] + equipment(h, bonuses)
    if h.specialty == ids.skill.resistance then percent += 5 end
    r.damage = math.max(0, r.damage - percent * e.hit.base // 100)
end

local function describe(e: api.Description, r: api.DescriptionResult)
    local percent = 0
    if e.kind == "skill" and e.id == ids.skill.resistance and e.rank > 0 then
        percent = e.rank * 5
        if e.rank == 3 then r.text = string.gsub(r.text, "20", "15", 1) end
    elseif e.kind == "specialty" and e.ability == 0 and e.subject == ids.skill.resistance then
        r.text = say("es.777.spec")
    elseif e.kind == "artifact" then
        percent = bonuses[e.id] or 0
    end
    if percent > 0 then
        r.text ..= say("es.777.desc", {percent=percent})
    end
end

return { onScenario = rules, onBattleDamage = damage, onBattleEstimate = damage, onDescription = describe }
