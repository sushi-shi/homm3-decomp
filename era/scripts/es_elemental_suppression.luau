--!strict
--@option 776
-- ERA Scripts 776
local api = require("./api")
local ids = require("./ids")
local say = require("./text_es776").say
local added = require("./wog_text").added
local ranks = { "es.basic", "es.advanced", "es.expert" }

local function rules(_e: api.Scenario, r: api.ScenarioResult)
    r.disableEagleEye = true
end

local function power(hero: api.DeployLeader): number
    local strength = hero.skills[ids.skill.eagleEye]
    if hero.specialty == ids.skill.eagleEye then strength += 1 end
    if hero.worn[ids.artifact.birdOfPerception] then strength += 1 end
    if hero.worn[ids.artifact.stoicWatchman] then strength += 1 end
    if hero.worn[ids.artifact.emblemOfCognizance] then strength += 2 end
    return strength
end

-- The stronger hero suppresses only the other side. Losing the last
-- rank for this attempt leaves the learned skill in its original slot.
local function deploy(e: api.BattleDeploy, r: api.BattleDeployResult)
    if e.stage ~= "opening" or e.leaders[0].id < 0 or e.leaders[1].id < 0 then return end
    local difference = power(e.leaders[0]) - power(e.leaders[1])
    if difference == 0 then return end
    local side = if difference > 0 then 1 else 0
    local ranks = e.leaders[side].skills
    for school = ids.skill.fireMagic, ids.skill.earthMagic do
        r.skillChanges[side * 28 + school] = -math.min(ranks[school], math.abs(difference))
    end
end

local function detail(rank: number): string
    return say("es.776.desc", {lv = rank}) .. say("es.776.neutralized")
end
local function skill(rank: number): string
    local text = "{" .. say(ranks[rank]) .. say("es.776.name") .. "}" .. detail(rank)
    if api.profile.wog_eagle_eye_i ~= nil then text ..= say(175166 + rank) end
    if api.profile.wog_eagle_eye_ii ~= nil then text ..= say(175169 + rank) end
    return text
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.id == ids.skill.eagleEye then
        r.text = if e.rank == 0 then say("es.776.name") else skill(e.rank)
    elseif e.kind == "specialty" and e.ability == 0 and e.subject == ids.skill.eagleEye then
        r.text = say("es.776.spec")
    elseif e.kind == "artifact" and e.id >= ids.artifact.birdOfPerception and e.id <= ids.artifact.emblemOfCognizance then
        local title = string.match(r.text, "^%b{}") or ""
        r.text = title .. detail(if e.id == ids.artifact.emblemOfCognizance then 2 else 1)
            .. say("es.period") .. added(e.id, e.difficulty) .. say("es.776.suppArt")
    end
end

return { onScenario = rules, onBattleDeploy = api.at(320, deploy), onDescription = describe }
