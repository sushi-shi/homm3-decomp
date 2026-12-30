--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Chance = require("../api/numbers")
local W = require("../api/world")
local specialty = require("./hero_armies").specialty
local spell = require("./hero_spells").id
local skill, item = C.skill, C.item

local function boarding(rank: number): number
    return G.measure("duration", 600, {rank = rank, high = 20000})
end

local function navigationRate(): number
    return G.measure("power", 100, {high = 200})
end

-- Advanced Classes uses Navigation's skill slot for Nobility. The specialty
-- adds its own percentage in full.
local function sailing(e: E.HeroNumber, r: E.HeroNumberResult)
    if G.enabled("advanced_classes") then return end
    r.value -= assert(e.hero):skill(skill.navigation) * 50 * (100 - navigationRate()) // 100
end

-- The skill makes up for the time that boarding and landing take. A
-- specialist counts one rank more.
local function board(e: E.HeroNumber, r: E.HeroNumberResult)
    if G.enabled("advanced_classes") then return end
    local hero = assert(e.hero)
    local rank = hero:skill(skill.navigation)
    if hero.specialty == specialty.secondary and hero.specialtySubject == skill.navigation then rank += 1 end
    r.value = math.max(0, hero.movement - boarding(rank))
end

local function travel(e: E.MapRules, r: E.MapRulesResult)
    if G.enabled("advanced_classes") or e.surface <= 0 or e.water > 0 then return end
    r.land = true
    r.disableSkills[skill.navigation] = true
    for _, id in ipairs({item.necklaceOfOceanGuidance, item.bootsOfLevitation, item.seaCaptainsHat, item.admiralsHat}) do
        r.disableArtifacts[id] = true
    end
    for _, id in ipairs({spell.summonBoat, spell.scuttleBoat, spell.waterWalk}) do
        r.disableSpells[id] = true
    end
    r.logisticsText = T.land_navigation.logistics()
end

local function school(e: E.SailingSkill, r: E.SailingSkillResult)
    -- Forbidden subjects are marked as known. Prefer fresh travel skills.
    for _, id in ipairs({skill.logistics, skill.pathfinding, skill.scouting, skill.learning}) do
        if e.known[id] == 0 then
            r.replace = id
            return
        end
    end
    for id = 0, #e.known - 1 do
        if id ~= skill.navigation and e.known[id] == 0 then
            r.replace = id
            return
        end
    end
end

local function describe(_: E.Configuring, _r: E.ConfiguringResult)
    local text, game = T.land_navigation, W.game
    local navigation = game:skill(skill.navigation)
    if G.enabled("advanced_classes") or not navigation then return end
    for rank = 1, 3 do
        local description = text.sailing({
            bonus = Chance.percentage(rank * 50 * navigationRate()), cost = boarding(rank), rank = game:rankName(rank),
        })
        if G.enabled("seamanship") then description ..= "\n" .. text.seamanship({rank = rank}) end
        navigation:setText(rank, description)
    end
    game.rules:describeSpecialty(specialty.secondary, skill.navigation, text.specialty())
end

return table.freeze({sailing = sailing, board = board, travel = travel, school = school, describe = describe})
