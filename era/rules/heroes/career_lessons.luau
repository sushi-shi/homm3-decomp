--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local A = require("./career_basics")
local Layout = require("./career_layouts")
local Paths = require("./career_progression")
local Skills = require("./career_skills")
local Sailing = require("./hero_sailing")
local W = require("../api/world")
local S, grandmaster = C.skill, C.mastery.grandmaster

-- The kinds of skills and heroes of the third profession. A new skill can
-- also be of any kind.
export type Leaning = number
local leaning = table.freeze({any = -1, might = 0, travel = 1, magic = 2})

-- What a draw looks for: a skill to raise from Advanced or from Basic, a new
-- one of the drawn kind, or any new one.
export type Aim = number
local aim = table.freeze({anyNew = -1, new = 0, basic = 1, advanced = 2})

-- The items of the level window. The skills stand in three columns.
export type Control = number
local control = table.freeze({
    heading = 3, firstFrame = 5, secondFrame = 6, thirdFrame = 7, lastFrame = 8, level = 11, gain = 13, portrait = 22,
    primarySkill = 23, class = 32, offered = 40, rank = 41, icon = 51, name = 61,
})

-- Two-offer Adventurers follow their home faction. Each row gives the
-- draw weights by skill ID, then by primary stat ID.
type Home = {skills: {[C.Skill]: number}, primary: {[C.Primary]: number}}
local hometown: {Home} = {
    {
        skills = {[S.first] = 2, 2, 6, 6, 10, 10, 6, 4, 2, 3, 4, 6, 0, 6, 2, 3, 3, 2, 1, 4, 4, 6, 3, 4, 2, 2, 3, 6},
        primary = {[C.primary.first] = 30, 30, 20, 20},
    },
    {
        skills = {[S.first] = 3, 5, 9, 10, 8, 5, 2, 3, 4, 3, 3, 7, 0, 4, 1, 2, 3, 3, 3, 4, 1, 6, 3, 5, 2, 1, 4, 8},
        primary = {[C.primary.first] = 25, 35, 15, 25},
    },
    {
        skills = {[S.first] = 8, 4, 7, 3, 6, 6, 2, 5, 4, 1, 4, 6, 0, 6, 2, 5, 4, 2, 3, 1, 1, 8, 2, 2, 6, 5, 4, 5},
        primary = {[C.primary.first] = 20, 15, 30, 35},
    },
    {
        skills = {[S.first] = 5, 2, 8, 9, 10, 7, 5, 3, 2, 1, 6, 4, 2, 5, 4, 1, 1, 3, 1, 5, 4, 5, 6, 4, 1, 2, 4, 2},
        primary = {[C.primary.first] = 30, 20, 30, 20},
    },
    {
        skills = {[S.first] = 3, 4, 10, 7, 7, 5, 0, 4, 4, 6, 4, 6, 8, 3, 1, 2, 1, 5, 1, 2, 2, 4, 10, 0, 2, 2, 1, 8},
        primary = {[C.primary.first] = 50, 5, 30, 15},
    },
    {
        skills = {[S.first] = 4, 1, 6, 9, 6, 6, 5, 5, 2, 2, 4, 6, 0, 10, 2, 4, 2, 4, 1, 6, 4, 4, 4, 4, 1, 4, 3, 3},
        primary = {[C.primary.first] = 30, 30, 30, 10},
    },
    {
        skills = {[S.first] = 5, 5, 10, 8, 3, 8, 5, 2, 1, 3, 4, 4, 0, 8, 3, 3, 1, 3, 1, 3, 6, 4, 5, 4, 2, 2, 5, 4},
        primary = {[C.primary.first] = 45, 25, 15, 15},
    },
    {
        skills = {[S.first] = 10, 1, 6, 7, 6, 5, 3, 4, 3, 3, 1, 9, 0, 5, 2, 2, 5, 3, 4, 2, 1, 6, 4, 5, 2, 2, 3, 8},
        primary = {[C.primary.first] = 20, 35, 20, 25},
    },
    {
        skills = {[S.first] = 3, 3, 6, 5, 6, 6, 2, 4, 3, 1, 3, 5, 3, 6, 4, 4, 4, 4, 3, 1, 3, 9, 4, 4, 3, 4, 4, 5},
        primary = {[C.primary.first] = 25, 25, 25, 25},
    },
}

-- The third profession uses its own tracks for might, travel, and magic.
local might, travel, magic = leaning.might, leaning.travel, leaning.magic
local tracks: {[C.Skill]: Leaning} = {
    [S.first] = travel, might, travel, travel, travel, travel, might, magic, magic, might, might, travel,
    might, travel, magic, magic, magic, magic, travel, might, might, travel, might, might, magic, magic, magic,
    might
}
local professions = {
    {name = "Knight", signature = S.leadership, excluded = S.magicScholar},
    {name = "Chaplain", signature = S.diplomacy, excluded = S.mysticism},
    {name = "Cleric", signature = S.intelligence, excluded = S.battleTactics},
    {name = "Ranger", signature = S.defense, excluded = S.schoolOfFireMagic},
    {name = "Pathfinder", signature = S.logistics, excluded = S.siegeBallistics},
    {name = "Druid", signature = S.magicResistance, excluded = S.battlefieldBallistics},
    {name = "Duke", signature = S.archery, excluded = S.schoolOfFireMagic},
    {name = "Alchemist", signature = S.magicScholar, excluded = S.firstAid},
    {name = "Wizard", signature = S.wisdom, excluded = S.offense},
    {name = "Demonologist", signature = S.battleTactics, excluded = S.schoolOfWaterMagic},
    {name = "Apostate", signature = S.luck, excluded = S.luck},
    {name = "Heretic", signature = S.schoolOfFireMagic, excluded = S.firstAid},
    {name = "Ghoul", signature = S.necromancy, excluded = S.estates},
    {name = "Doomed", signature = S.learning, excluded = S.schoolOfWaterMagic},
    {name = "Necromancer", signature = S.schoolOfEarthMagic, excluded = S.luck},
    {name = "Overlord", signature = S.offense, excluded = S.schoolOfAirMagic},
    {name = "Outlaw", signature = S.estates, excluded = S.schoolOfWaterMagic},
    {name = "Warlock", signature = S.sorcery, excluded = S.luck},
    {name = "Barbarian", signature = S.battlefieldBallistics, excluded = S.learning},
    {name = "Raider", signature = S.scouting, excluded = S.schoolOfWaterMagic},
    {name = "Hexer", signature = S.schoolOfAirMagic, excluded = S.defense},
    {name = "Beastmaster", signature = S.firstAid, excluded = S.schoolOfFireMagic},
    {name = "Wanderer", signature = S.pathfinding, excluded = S.magicResistance},
    {name = "Witch", signature = S.schoolOfWaterMagic, excluded = S.archery},
    {name = "Elementalist", signature = S.siegeBallistics, excluded = S.magicResistance},
    {name = "Planeswalker", signature = S.eagleEye, excluded = S.battleTactics},
    {name = "Enchanter", signature = S.mysticism, excluded = S.firstAid},
}

-- Combine one faction row with one profession row. The first four weights
-- choose a primary stat and the last three favor a secondary skill track.
local professionRow, trackColumn = 10, 5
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

local fighters: {C.Specialty} = {
    C.specialty.creature, C.specialty.creatureUniversal, C.specialty.creatureUpgrade, C.specialty.dragons
}

-- What the specialty of the hero is good for.
local function track(hero: W.Hero): Leaning
    if G.enabled("advanced_classes") and Paths.explorer(hero.id) then return travel end
    local kind, subject = hero.specialty, hero.specialtySubject
    if kind == C.specialty.secondarySkill and subject >= S.first and subject < S.count then return tracks[subject] end
    if kind == C.specialty.spell then return magic end
    return if A.oneOf(kind, fighters) then might else travel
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
        if hero.specialty ~= C.specialty.secondarySkill or hero.specialtySubject ~= S.firstAid then continue end
        hero.book = false
        for id = C.spell.first, C.spell.lastCombatSpell do
            if hero:knows(id) then hero:forget(id) end
        end
    end
end

-- Skills that a level may still offer, each with its weight.
local function pool(hero: W.Hero, weight: (C.Skill) -> number, taken: {C.Skill}): {[C.Skill]: number}
    local weights: {[C.Skill]: number} = {}
    for id = S.first, S.last do
        weights[id] = if not table.find(taken, id) and hero:mayLearn(id) then weight(id) else 0
    end
    return weights
end

-- The third profession prefers one track for a new skill (tier zero) and
-- allows any track on the last pass. Empty pools consume no random draw.
local priority: {{Aim}} = {
    {aim.advanced, aim.basic, aim.new, aim.anyNew},
    {aim.basic, aim.new, aim.advanced, aim.anyNew},
    {aim.new, aim.basic, aim.advanced, aim.anyNew}
}
type Course = {primary: C.Primary, offers: {C.Skill}, favorite: C.Row}
local function course(hero: W.Hero): Course
    local extended, faction: C.Faction = G.enabled("advanced_classes"), hero.profession // 2
    local profession = profession(hero)
    local home, path = rates[faction + 1], rates[professionRow + track(hero)]
    local primary: {[C.Primary]: number}, groups: {[Leaning]: number} = {}, {}
    for i = C.primary.attack, C.primary.knowledge do primary[i] = home[i + 1] + path[i + 1] end
    for i = might, magic do groups[i] = home[i + trackColumn] + path[i + trackColumn] end
    -- A joined skill hides the one that this profession excludes or favors.
    local dry = Sailing.dry()
    local function same(id: C.Skill, other: C.Skill): boolean
        return id == other or (G.enabled("warfare") and Skills.warfareSkill(id) and Skills.warfareSkill(other))
    end
    local function allowed(id: C.Skill): boolean
        if hero:rank(id) > C.mastery.none then return true end
        if same(id, profession.excluded) or (id == S.navigation and dry and not extended) then return false end
        return if id == S.necromancy then faction == C.faction.necropolis
            elseif id == S.leadership then faction ~= C.faction.necropolis else true
    end

    local result: Course = {primary = A.weighted(primary, C.primary.count), offers = {}, favorite = C.row.none}
    local offers = result.offers
    local signature: C.Skill = S.none
    for id = S.first, S.last do
        if same(id, profession.signature) and hero:mayLearn(id) and allowed(id) then signature = id end
    end
    local chance = G.measure("chance", 0)
    if signature >= S.first and chance ~= 0 and G.roll(1, 10000) <= chance then offers[1] = signature end
    for slot = 1, 3 do
        if not offers[slot] then
            for _, tier in ipairs(priority[slot]) do
                local group: Leaning = if tier == aim.new then A.weighted(groups, 3) else leaning.any
                local id = A.weighted(pool(hero, function(skill: C.Skill): number
                    -- An Expert who may rise counts as Advanced.
                    local fits = (group < might or group == tracks[skill])
                        and math.min(C.mastery.advanced, hero:rank(skill)) == math.max(aim.new, tier)
                    return if fits and allowed(skill) then 1 else 0
                end, offers), S.count)
                if id >= S.first then
                    offers[slot] = id
                    break
                end
            end
        end
        if not offers[slot] then break end
    end
    local wishes: {number} = {}
    for i, id in ipairs(offers) do wishes[i - 1] = groups[tracks[id]] + hero:rank(id) + (if id == signature then 6 else 0) end
    if #offers > 0 and not (hero.owner and hero.owner.human) then result.favorite = A.weighted(wishes, #offers) + 1 end
    return result
end

-- The level window with room for three skills.
--
--   +---------------------------------+
--   |     Name gains a new level      |
--   | [primary]  [portrait] [primary] |
--   |  Level: 4    Class     Skill +1 |
--   |       Skills for learning:      |
--   |   Basic     Advanced    Basic   |
--   | [skill 1]  [skill 2]  [skill 3] |
--   |  Wisdom    Logistics    Luck    |
--   |     hint of the item below      |
--   +---------------------------------+
local heading, frames, level, wins, portrait, primary = control.heading,
    {control.firstFrame, control.secondFrame, control.thirdFrame, control.lastFrame}, control.level, control.gain,
    control.portrait, control.primarySkill
local noSkill = 0 -- the empty picture of the file
local function frame(id: C.Skill, rank: C.Mastery): C.Frame
    if rank <= C.mastery.expert then return 3 * id + 2 + rank end
    return if W.game.rules.classMedia then 85 + 2 * id + rank - 2 else 3 * id + 5
end

local function pick(hero: W.Hero, c: Course): C.Row
    local ui, text, rules = W.ui, T.third_class, W.game.rules
    local gain = (W.game:primaryName(c.primary) or "") .. " +1"
    local labels: {string} = {}
    for _, id in ipairs(c.offers) do
        table.insert(labels, Skills.rankName[math.min(grandmaster, hero:rank(id) + 1)] .. " " .. G.name("skill", id))
    end
    local window = ui:layout("opt733.txt", Layout.dialog.level, false)
    if not window then
        if #labels == 0 then
            ui:message(text.levelUp({hero = hero.name}) .. "\n" .. gain)
            return C.row.none
        end
        -- bare number: waits for C.answer.first
        return ui:radio(text.levelUp({hero = hero.name}) .. "\n" .. gain, labels, 1) or 1
    end
    ui:sound("nwherolv.82m")
    Layout.text(window, heading, text.levelUp({hero = hero.name}))
    Layout.text(window, level, if rules.levelCap > hero.level then text.levelWithCap({level = hero.level, cap = rules.levelCap})
        else text.level({level = hero.level}))
    Layout.text(window, control.class, hero.title)
    Layout.text(window, wins, gain)
    Layout.text(window, control.offered, if #labels > 0 then text.chooseSkill() else text.noSkills())
    Layout.picture(window, portrait, hero.portrait)
    Layout.hint(window, portrait, text.heroHint())
    Layout.frame(window, primary, c.primary)
    local numbers = table.clone(frames)
    table.insert(numbers, portrait)
    for i = 1, 3 do
        local id = c.offers[i]
        Layout.picture(window, control.icon + i - 1, if rules.classMedia then "acskil82.def" else "secsk82.def")
        Layout.frame(window, control.icon + i - 1, if id then frame(id, hero:rank(id) + 1) else noSkill)
        Layout.hint(window, control.icon + i - 1, text.skillHint())
        Layout.text(window, control.rank + i - 1,
            if id then Skills.rankName[math.min(grandmaster, hero:rank(id) + 1)] else "")
        Layout.text(window, control.name + i - 1, if id then G.name("skill", id) else "")
        table.insert(numbers, control.icon + i - 1)
    end
    Layout.open(window, numbers)
    local chosen: C.Row = C.row.none
    while true do
        local number, right = Layout.click(window, numbers)
        local place = if number then number - control.icon + 1 else C.row.none
        local id = c.offers[place]
        if right then
            if id then
                local skill = W.game:skill(id)
                if skill then ui:popup(skill:text(math.min(grandmaster, hero:rank(id) + 1))) end
            else
                hero:show()
            end
        elseif id then
            chosen = place
            break
        elseif #labels == 0 then
            break
        elseif not number then
            -- Escape takes the first one, for a level needs an answer.
            chosen = 1
            break
        end
    end
    ui:sound("Button.wav")
    window:close()
    return chosen
end

local function threeChoices(e: E.LevelOffered, r: E.LevelOfferedResult)
    local hero = e.hero
    if r.handled or r.primary < C.primary.first
        or (G.enabled("advanced_classes") and not e.setup and not hero.owner) then return end
    r.handled = true
    local c = course(hero)
    hero:improve(c.primary, 1)
    local choice = math.min(#c.offers, math.max(1, c.favorite))
    if not e.setup and hero.owner and hero.owner.present then choice = pick(hero, c) end
    local id = c.offers[choice]
    if id then hero:setSkill(id, hero:rank(id) + 1) end
end

-- The two skills of a level: one that the hero has and can raise, and a new one.
local raised, added = 0, 1
local ofMagic = 1 -- every second profession, after one of might

-- An Adventurer draws by the home of the hero, and the heroes of magic take
-- to the spells after level 15.
local function careerOffers(e: E.LevelOffered, r: E.LevelOfferedResult)
    local hero = e.hero
    if r.handled or r.primary < C.primary.first then return end
    if hero.id == C.hero.clova and e.level == 50 and hero:primaryRoom(C.primary.power) >= 2 then
        hero:improve(C.primary.power, 2)
        if not e.setup and hero.owner and hero.owner.present then
            W.ui:message(T.advanced_classes.training.uland({level = e.level, power = 2}))
        end
    end
    if G.enabled("third_class") then return end
    if Paths.explorer(hero.id) then
        if e.setup or not hero.owner then return end
        local weights = hometown[hero.id // 16 + 1]
        r.primary = A.weighted(weights.primary, C.primary.count)
        local taken: {C.Skill} = {}
        local first = raised
        for id = S.first, S.last do
            if hero:rank(id) > C.mastery.none and hero:mayLearn(id) then first = added end
        end
        for slot = first, added do
            local id = A.weighted(pool(hero, function(skill: C.Skill): number
                if hero:rank(skill) > C.mastery.none then return 0 end
                local weight = weights.skills[skill]
                -- A joined skill has the best weight among its three.
                if G.enabled("warfare") and Skills.warfareSkill(skill) then
                    for _, other in ipairs(Skills.machineSkills) do weight = math.max(weight, weights.skills[other]) end
                end
                return weight
            end, taken), S.count)
            if id >= S.first then
                r.offers[slot] = id
                table.insert(taken, id)
            end
        end
    elseif e.level >= 15 and hero.profession % 2 == ofMagic then
        if r.primary < C.primary.power and G.roll(1, 3) == 1 then
            r.primary = G.roll(C.primary.power, C.primary.knowledge)
        end
        if r.primary == C.primary.knowledge and A.chance(25) then r.primary = C.primary.power end
    end
end

return table.freeze({
    classTitle = classTitle, healers = healers, threeChoices = threeChoices, careerOffers = careerOffers,
})
