--!strict
-- ERA Scripts 773, including the surface check in ES_773_Initialization.
local api = require("./api")
local es = require("./es")
local ids = require("./ids")
local skill, item, spell = ids.skill, ids.artifact, ids.spell
local text = require("./english").es773
local descriptions = { text.desc1, text.desc2, text.desc3 }
local alternatives = { skill.logistics, skill.pathfinding, skill.scouting, skill.learning }

local function travel(e: api.Navigation, r: api.NavigationResult)
    if api.profile.advanced_classes~=nil then return end
    r.board = 600 - 100 * (e.mastery + (if e.specialist then 1 else 0))
    r.seaPercent = 20
end

local function prepare(e: api.MapRules, r: api.MapRulesResult)
    if api.profile.advanced_classes~=nil or not es.landMode(e.surface, e.water) then return end
    r.land = true
    r.logisticsText = text.logSpec
    r.disableSkills[skill.navigation] = true
    r.disableArtifacts[item.necklaceOfOceanGuidance] = true
    r.disableArtifacts[item.bootsOfLevitation] = true
    r.disableArtifacts[item.seaCaptainsHat] = true
    r.disableArtifacts[item.admiralsHat] = true
    r.disableSpells[spell.summonBoat] = true
    r.disableSpells[spell.scuttleBoat] = true
    r.disableSpells[spell.waterWalk] = true
end

local function replace(e: api.SailingSkill, r: api.SailingSkillResult)
    if api.profile.advanced_classes~=nil then return end
    for _, candidate in alternatives do
        if not e.university or e.known[candidate] == 0 then
            r.replace = candidate
            return
        end
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if api.profile.advanced_classes~=nil then return end
    if e.kind == "skill" and e.id == skill.navigation and e.rank > 0 then
        r.text = descriptions[e.rank]
    elseif e.kind == "specialty" and e.ability == 0 and e.subject == skill.navigation then
        r.text = text.spec
    end
end

return { onNavigation = travel, onMapRules = prepare, onSailingSkill = replace, onDescription = describe }
