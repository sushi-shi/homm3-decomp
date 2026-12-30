--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local A = require("./career_basics")
local Paths = require("./career_progression")
local Skills = require("./career_skills")
local Sailing = require("./hero_sailing")
local W = require("../api/world")
local specialty = require("./hero_armies").specialty
local S = C.skill

-- Two-offer Adventurers follow their home faction. Each row gives the
-- draw weights by skill ID, then by primary stat ID.
local hometown = {
    {
        skills = {[0] = 2, 2, 6, 6, 10, 10, 6, 4, 2, 3, 4, 6, 0, 6, 2, 3, 3, 2, 1, 4, 4, 6, 3, 4, 2, 2, 3, 6},
        primary = {[0] = 30, 30, 20, 20},
    },
    {
        skills = {[0] = 3, 5, 9, 10, 8, 5, 2, 3, 4, 3, 3, 7, 0, 4, 1, 2, 3, 3, 3, 4, 1, 6, 3, 5, 2, 1, 4, 8},
        primary = {[0] = 25, 35, 15, 25},
    },
    {
        skills = {[0] = 8, 4, 7, 3, 6, 6, 2, 5, 4, 1, 4, 6, 0, 6, 2, 5, 4, 2, 3, 1, 1, 8, 2, 2, 6, 5, 4, 5},
        primary = {[0] = 20, 15, 30, 35},
    },
    {
        skills = {[0] = 5, 2, 8, 9, 10, 7, 5, 3, 2, 1, 6, 4, 2, 5, 4, 1, 1, 3, 1, 5, 4, 5, 6, 4, 1, 2, 4, 2},
        primary = {[0] = 30, 20, 30, 20},
    },
    {
        skills = {[0] = 3, 4, 10, 7, 7, 5, 0, 4, 4, 6, 4, 6, 8, 3, 1, 2, 1, 5, 1, 2, 2, 4, 10, 0, 2, 2, 1, 8},
        primary = {[0] = 50, 5, 30, 15},
    },
    {
        skills = {[0] = 4, 1, 6, 9, 6, 6, 5, 5, 2, 2, 4, 6, 0, 10, 2, 4, 2, 4, 1, 6, 4, 4, 4, 4, 1, 4, 3, 3},
        primary = {[0] = 30, 30, 30, 10},
    },
    {
        skills = {[0] = 5, 5, 10, 8, 3, 8, 5, 2, 1, 3, 4, 4, 0, 8, 3, 3, 1, 3, 1, 3, 6, 4, 5, 4, 2, 2, 5, 4},
        primary = {[0] = 45, 25, 15, 15},
    },
    {
        skills = {[0] = 10, 1, 6, 7, 6, 5, 3, 4, 3, 3, 1, 9, 0, 5, 2, 2, 5, 3, 4, 2, 1, 6, 4, 5, 2, 2, 3, 8},
        primary = {[0] = 20, 35, 20, 25},
    },
    {
        skills = {[0] = 3, 3, 6, 5, 6, 6, 2, 4, 3, 1, 3, 5, 3, 6, 4, 4, 4, 4, 3, 1, 3, 9, 4, 4, 3, 4, 4, 5},
        primary = {[0] = 25, 25, 25, 25},
    },
}

-- The third profession uses its own tracks for might, travel, and magic.
local tracks = {[0] = 1, 0, 1, 1, 1, 1, 0, 2, 2, 0, 0, 1, 0, 1, 2, 2, 2, 2, 1, 0, 0, 1, 0, 0, 2, 2, 2, 0}
local professions = {
    {name = "Knight", signature = S.leadership, excluded = S.scholar},
    {name = "Chaplain", signature = S.diplomacy, excluded = S.mysticism},
    {name = "Cleric", signature = S.intelligence, excluded = S.tactics},
    {name = "Ranger", signature = S.armorer, excluded = S.fireMagic},
    {name = "Pathfinder", signature = S.logistics, excluded = S.ballistics},
    {name = "Druid", signature = S.resistance, excluded = S.artillery},
    {name = "Duke", signature = S.archery, excluded = S.fireMagic},
    {name = "Alchemist", signature = S.scholar, excluded = S.firstAid},
    {name = "Wizard", signature = S.wisdom, excluded = S.offence},
    {name = "Demonologist", signature = S.tactics, excluded = S.waterMagic},
    {name = "Apostate", signature = S.luck, excluded = S.luck},
    {name = "Heretic", signature = S.fireMagic, excluded = S.firstAid},
    {name = "Ghoul", signature = S.necromancy, excluded = S.estates},
    {name = "Doomed", signature = S.learning, excluded = S.waterMagic},
    {name = "Necromancer", signature = S.earthMagic, excluded = S.luck},
    {name = "Overlord", signature = S.offence, excluded = S.airMagic},
    {name = "Outlaw", signature = S.estates, excluded = S.waterMagic},
    {name = "Warlock", signature = S.sorcery, excluded = S.luck},
    {name = "Barbarian", signature = S.artillery, excluded = S.learning},
    {name = "Raider", signature = S.scouting, excluded = S.waterMagic},
    {name = "Hexer", signature = S.airMagic, excluded = S.armorer},
    {name = "Beastmaster", signature = S.firstAid, excluded = S.fireMagic},
    {name = "Wanderer", signature = S.pathfinding, excluded = S.resistance},
    {name = "Witch", signature = S.waterMagic, excluded = S.archery},
    {name = "Elementalist", signature = S.ballistics, excluded = S.resistance},
    {name = "Planeswalker", signature = S.eagleEye, excluded = S.tactics},
    {name = "Enchanter", signature = S.mysticism, excluded = S.firstAid},
}

-- Combine one faction row with one profession row. The first four weights
-- choose a primary stat and the last three favor a secondary skill track.
local rates = {
    {3, 3, 3, 3, 3, 2, 3},
    {2, 4, 3, 3, 3, 3, 2},
    {1, 2, 4, 5, 2, 2, 4},
    {4, 3, 3, 2, 3, 3, 2},
    {2, 2, 4, 4, 2, 3, 3},
    {3, 2, 4, 3, 3, 2, 3},
    {5, 3, 2, 2, 3, 3, 2},
    {1, 5, 3, 3, 3, 2, 3},
    {2, 3, 3, 4, 2, 4, 2},

    {3, 3, 1, 1, 6, 4, 2},
    {2, 2, 2, 2, 4, 4, 4},
    {1, 1, 3, 3, 2, 4, 6},
}

local fighters = {specialty.troops, specialty.fixedTroops, specialty.promotion, 7}

-- 0 might, 1 travel, 2 magic, by the hero's specialty.
local function track(hero: W.Hero): number
    if G.enabled("advanced_classes") and Paths.explorer(hero.id) then return 1 end
    local kind, subject = hero.specialty, hero.specialtySubject
    if kind == specialty.secondary and subject >= 0 and subject < 28 then return tracks[subject] end
    if kind == specialty.spell then return 2 end
    return if A.oneOf(kind, fighters) then 0 else 1
end

local function profession(hero: W.Hero)
    return professions[3 * (hero.profession // 2) + track(hero) + 1]
end

local function classTitle(e: E.HeroText, r: E.HeroTextResult)
    r.title = profession(e.hero).name
end

-- A specialist for First Aid starts without a book and its spells. What
-- the map or a campaign gives comes later and stays.
local function healers(_: E.MapRead, _r: E.MapReadResult)
    for _, hero in ipairs(W.game.heroes) do
        if hero.specialty ~= specialty.secondary or hero.specialtySubject ~= S.firstAid then continue end
        hero.book = false
        for id = 0, 69 do
            if hero:knows(id) then hero:forget(id) end
        end
    end
end

-- Joining machine skills consumes one slot. Keep an existing representative
-- if possible and fall back to the first allowed icon for a new skill.
local function offers(e: E.HeroLevel, r: E.HeroLevelResult)
    local machine = if Skills.warfareSkill(e.representative) then e.representative else S.artillery
    local learned = false
    local used = 0
    for id = 0, 27 do
        if e.ranks[id] == 0 then continue end
        if e.warfare and Skills.warfareSkill(id) then
            if learned then continue end
            learned = true
            if e.ranks[machine] == 0 then machine = id end
        end
        used += 1
    end
    if e.warfare and not learned and e.forbidden[machine] then
        for _, id in ipairs(Skills.machineSkills) do
            if not e.forbidden[id] then
                machine = id
                break
            end
        end
    end

    local function representative(id: number): number
        return if e.warfare and Skills.warfareSkill(id) then machine else id
    end

    local function legal(id: number): boolean
        if id ~= representative(id) or e.levels[id] >= 3 or e.ranks[id] >= 5 then return false end
        if e.ranks[id] == 0 and (used >= e.limit or e.forbidden[id]) then return false end
        for slot = 0, #r.options - 1 do
            if representative(r.options[slot]) == id then return false end
        end
        return true
    end
    return {representative = representative, legal = legal}
end

-- Try a preferred track when looking for a new skill (tier zero), then
-- allow any track on the last pass. Empty pools consume no random draw.
local priority = {{2, 1, 0, -1}, {1, 0, 2, -1}, {0, 1, 2, -1}}
local function threeChoices(e: E.HeroLevel, r: E.HeroLevelResult)
    local extended = G.enabled("advanced_classes")
    if e.solo or e.third or e.banked or (extended and not e.started and not e.setup) then return end
    local phase = if extended and e.started then "prepare" else "award"
    if e.phase ~= phase then return end
    local hero = assert(W.game:hero(e.hero))
    local faction = e.profession // 2
    local profession = profession(hero)
    local home, path = rates[faction + 1], rates[10 + track(hero)]
    local primary: {number} = {}
    local groups: {number} = {}
    for i = 0, 3 do primary[i] = home[i + 1] + path[i + 1] end
    for i = 0, 2 do groups[i] = home[i + 5] + path[i + 5] end
    local draw = offers(e, r)
    local excluded = draw.representative(profession.excluded)
    local dry = Sailing.dry()
    local function allowed(id: number): boolean
        if not draw.legal(id) then return false end
        if e.ranks[id] > 0 then return true end
        if id == excluded or (id == S.navigation and dry and not extended) then return false end
        if id == S.necromancy and faction ~= 4 then return false end
        if id == S.leadership and faction == 4 then return false end
        return true
    end

    r.action = "choices"
    r.primary = A.weighted(primary, 4)
    local signature = draw.representative(profession.signature)
    local chance = G.measure("chance", 0)
    if allowed(signature) and chance ~= 0 and G.roll(1, 10000) <= chance then
        r.options[0] = signature
    end
    local count = 0
    for slot = 0, 2 do
        if r.options[slot] < 0 then
            for _, tier in ipairs(priority[slot + 1]) do
                local pool: {number} = {}
                local group = if tier == 0 then A.weighted(groups, 3) else -1
                for id = 0, 27 do
                    if (group < 0 or group == tracks[id]) and e.levels[id] == math.max(0, tier) and allowed(id) then
                        pool[id] = 1
                    end
                end
                local id = A.weighted(pool, 28)
                if id >= 0 then
                    r.options[slot] = id
                    break
                end
            end
        end
        if r.options[slot] < 0 then break end
        count += 1
    end
    if not e.human and count > 0 then
        local desirability: {number} = {}
        for i = 0, count - 1 do
            local id = r.options[i]
            desirability[i] = groups[tracks[id]] + e.ranks[id] + (if id == signature then 6 else 0)
        end
        r.selected = A.weighted(desirability, count)
    end
end

local function threeTitles(e: E.HeroSheet, r: E.HeroSheetResult)
    if e.view ~= "level" or e.places ~= 3 then return end
    local text = T.third_class
    r.news = text.levelUp({hero = e.hero})
    r.level = if e.level < e.cap then text.levelWithCap({level = e.level, cap = e.cap}) else text.level({level = e.level})
    r.primary = e.primary .. " +1"
    r.profession = e.profession
    r.offers = if e.offers > 0 then text.chooseSkill() else text.noSkills()
    r.heroHint = text.heroHint()
    r.skillHint = text.skillHint()
end

local function prepareCareer(e: E.HeroLevel, r: E.HeroLevelResult)
    if e.third or e.banked then return end
    r.action = "prepare"
    r.primary = e.primary
    -- Leave both draws with the game until a class rule replaces one.
    r.options[0] = -2
    r.options[1] = -2
    if e.hero == C.hero.uland and e.level == 50 and e.room[2] >= 2 then
        r.gains[2] = 2
        r.notice = T.advanced_classes.training.uland({level = e.level, power = r.gains[2]})
    end
    if G.enabled("third_class") and not e.solo then return end
    if Paths.explorer(e.hero) then
        if not e.started then return end
        local weights = hometown[e.hero // 16 + 1]
        r.primary = A.weighted(weights.primary, 4)
        local draw = offers(e, r)
        local first = 0
        for id = 0, 27 do
            if e.ranks[id] > 0 and draw.legal(id) then
                first = 1
                break
            end
        end
        for slot = first, 1 do
            local pool: {number} = {}
            for id = 0, 27 do
                local key = draw.representative(id)
                if not e.forbidden[id] and e.ranks[key] == 0 and draw.legal(key) then
                    -- A joined skill uses the best legal weight among its three icons.
                    pool[key] = math.max(pool[key] or 0, weights.skills[id])
                end
            end
            local id = A.weighted(pool, 28)
            if id >= 0 then r.options[slot] = id end
        end
    elseif e.level >= 15 and e.profession % 2 == 1 then
        if r.primary < 2 and G.roll(1, 3) == 1 then r.primary = G.roll(2, 3) end
        if r.primary == 3 and A.chance(25) then r.primary = 2 end
    end
end

return table.freeze({
    prepareCareer = prepareCareer, classTitle = classTitle, healers = healers, threeChoices = threeChoices, threeTitles = threeTitles,
})
