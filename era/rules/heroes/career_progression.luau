--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Id = require("../api/ids")
local Career = require("../api/career")
local W = require("../api/world")
local A = require("./career_basics")
local Careers = require("./careers")
local Gear = require("./career_gear")
local Skills = require("./career_skills")
local weights = require("./weights")

-- Use the same point table as the high-level career rule. The sheet and
-- level offers address each skill by the game's numeric ID.
type Weight = {points: {number}, track: number}
local careers: {Weight} = {}
for i, skill in ipairs(Id.skills) do
    local row = weights[skill]
    careers[i - 1] = {points = {row[1], row[2], row[3]}, track = row[4]}
end

local pathName = {[0] = "Unchosen", "Warrior", "Mage", "Battlemage", "Adventurer", "Hunter", "Druid"}
local professions = {
    "Chaplain", "Pathfinder", "Seeker", "Apostate", "Doomed", "Outlaw", "Raider", "Wanderer", "Enchanter",
}
local paths = {A.Warrior, A.Mage, A.Explorer, A.Battlemage, A.Hunter, A.Druid}
local thresholds = {10, 20, 35, 58}

local function explorer(hero: number): boolean
    return A.oneOf(hero, {
        3, 8, 15, 23, 27, 29, 43, 47, 48, 60, 69, 70, 78, 79, 84, 85, 91, 94, 106, 109, 122, 123, 124, 142, 143,
    })
end

local function affinity(hero: number): {number}
    if hero == C.hero.lordHaart then return {-7, 0, 7} end
    if hero == C.hero.adela then return {5, 0, -5} end
    if hero == C.hero.terek or hero == C.hero.zubin then return {1, 1, 0} end
    if A.oneOf(hero, {C.hero.neela, C.hero.olema, C.hero.ash, C.hero.xsi, C.hero.darkstorn, C.hero.mirlanda, C.hero.brissa, C.hero.labetha}) then return {6, -4, 0} end
    if A.oneOf(hero, {C.hero.isra, C.hero.clavius, C.hero.vidomina, C.hero.nagash}) then return {2, -4, 2} end
    return {0, 0, 0}
end

local function title(path: number, level: number): string
    if path == 0 or path == A.Battlemage or path == A.Hunter or path == A.Druid then return pathName[path] end
    return Skills.rankName[level] .. " " .. pathName[path]
end

local function careerBenefits(path: number): string
    local text = T.advanced_classes.career
    if path == A.Warrior then return text.warrior() end
    if path == A.Mage then return text.mage() end
    if path == A.Battlemage then return text.battlemage() end
    if path == A.Explorer then return text.adventurer() end
    if path == A.Hunter then return text.hunter() end
    if path == A.Druid then return text.druid() end
    return text.unchosen()
end

-- Losing points can suspend a path without forgetting the hero's choice.
-- A second active track always makes a mixed class at Master rank.
local function standing(chosen: number, points: {number}, master: number, grand: number)
    local path, level = 0, 0
    for i = 0, 2 do
        local track = bit32.lshift(1, i)
        if bit32.btest(chosen, track) and points[i] >= master then
            level = if path == 0 and points[i] >= grand then 5 else 4
            path = bit32.bor(path, track)
        end
    end
    return {path = path, level = level}
end

type Tally = {read points: {number}, read thresholds: {number}, read shares: {number}}
type Deeds = {read commander: number, read kills: number, read equipped: {number}}

local function scores(hero: number, level: number, limit: number, ranks: {number}, facts: Deeds,
    info: Tally, joined: boolean)
    for i, base in ipairs(thresholds) do
        local lower = if i > 1 then info.thresholds[i - 2] + 1 else 1
        info.thresholds[i - 1] = if limit < 10 then base else G.measure("limit", base, {
            rank = i + 1, low = lower, high = 996 + i,
        })
    end

    local machines = math.max(ranks[C.skill.ballistics], ranks[C.skill.artillery], ranks[C.skill.firstAid])
    local bias = affinity(hero)
    local tribute = if facts.commander == 16 then facts.kills // 25 else 0
    local easy = A.enabled(A.EasierClasses)
    local allowance = if easy then G.measure("reward", 0, {level = level, low = 0, high = 100}) else 0
    local badge = if facts.equipped[C.item.badgeOfCourage] > 0 then 1 else 0
    info.shares[6] = allowance
    info.shares[7] = if easy then G.measure("reward", 0, {level = 100, low = 0, high = 100}) else 0
    info.shares[8] = badge

    for i = 0, 2 do
        local base = bias[i + 1] + tribute
        info.shares[i] = base
        local track = bit32.lshift(1, i)
        for id = 0, 27 do
            if Skills.careerSkill(id, joined) ~= id then continue end
            local rank = if joined and id == C.skill.artillery then machines else ranks[id]
            if rank == 0 then continue end
            base += careers[id].points[i + 1]
            if rank >= 4 and careers[id].track == track then info.shares[i + 3] += 2 end
        end
        local bonus = 5
        for _, piece in ipairs(Gear.regalia[i]) do
            if facts.equipped[piece] == 0 then bonus = 0 end
        end
        info.points[i] = math.min(10000, base + info.shares[i + 3] + allowance + badge + bonus)
    end
end

-- The paths that add to the chosen one and that the points allow.
type Opening = {read path: number, read level: number, read weight: number}
local function openings(chosen: number, info: Tally): {Opening}
    local open: {Opening} = {}
    for _, path in ipairs(paths) do
        if chosen == path or bit32.band(path, chosen) ~= chosen then continue end
        local option = standing(path, info.points, info.thresholds[2], info.thresholds[3])
        if option.path ~= path then continue end
        -- Prefer a Grandmaster specialty, then the best pair of compatible tracks.
        local weight = if option.level == 5 then 50000 else 0
        for i = 0, 2 do
            if bit32.btest(path, bit32.lshift(1, i)) then weight += 10001 + info.points[i] end
        end
        table.insert(open, {path = path, level = option.level, weight = weight})
    end
    return open
end

-- A hero who does not choose takes the best path until the class is complete.
local function advance(open: {Opening}, chosen: number, previous: number): number
    local best: Opening? = nil
    for _, option in ipairs(open) do
        if option.weight > (if best then best.weight else 0) then best = option end
    end
    return if best and previous ~= 5 then best.path else chosen
end

local function choose(hero: Career.Hero, info: E.ClassInfo, review: Career.Review,
    chosen: number, previous: number): number
    local open = openings(chosen, info)
    if not (A.enabled(A.ChooseCareer) and hero.facts.human) then return advance(open, chosen, previous) end
    local options: {Career.Option} = {}
    for _, option in ipairs(if review.interactive then open else {}) do
        local line = title(option.path, option.level)
        for i = 0, 2 do
            if bit32.btest(option.path, bit32.lshift(1, i)) then
                line ..= " " .. tostring(info.points[i]) .. "/" .. tostring(info.thresholds[2])
            end
        end
        table.insert(options, {path = option.path, label = line})
    end
    if #options == 0 then return chosen end

    local text = T.advanced_classes.career
    local selected = Career.choose(review, text.choose({hero = hero.name}), options, text.nextLevel(), {
        {levels = 2, label = text.waitLevels({levels = 2})},
        {levels = 5, label = text.waitLevels({levels = 5})},
        {levels = 1000, label = text.keepChoice()},
    })
    return if selected == 0 then chosen else selected
end

local function outline(name: string, chosen: number, level: number, info: Tally): string
    local summary = name .. " - " .. title(chosen, level) .. "\n"
    for i = 0, 2 do
        summary ..= pathName[bit32.lshift(1, i)] .. " " .. tostring(info.points[i]) .. "  "
    end
    return summary .. "\nMaster " .. tostring(info.thresholds[2]) .. "   Grandmaster " .. tostring(info.thresholds[3])
end

local function career(hero: Career.Hero, info: E.ClassInfo, review: Career.Review?)
    local ranks, facts = hero.ranks, hero.facts
    local joined = G.enabled("warfare")
    scores(hero.id, hero.level, hero.limit, ranks, facts, info, joined)

    -- Only a class active before this level unlocks its higher offers.
    local master, grand = info.thresholds[2], info.thresholds[3]
    local chosen = if facts.chosen <= #pathName then facts.chosen else 0
    local before = standing(chosen, info.points, master, grand)
    local open = A.enabled(A.OpenMastery)
    for id = 0, 27 do
        local track = careers[Skills.careerSkill(id, joined)].track
        local eligible = (track == 0 or bit32.btest(track, before.path)) and ranks[id] < before.level
        info.permitted[id] = ranks[id] >= 3 and ranks[id] < 5 and (open or eligible)
    end
    if review then chosen = choose(hero, info, review, chosen, before.level) end
    local current = standing(chosen, info.points, master, grand)
    local gained = bit32.btest(current.path, bit32.bnot(facts.path))
    Career.promote(hero, info, chosen, current.level, current.path, gained)
    info.oldIcons = A.enabled(A.ClassicIcons)
    if current.path ~= 0 then
        info.title = title(current.path, current.level)
    elseif explorer(hero.id) then
        info.title = professions[facts.profession // 2 + 1]
    end
    local summary = outline(hero.name, chosen, current.level, info)
    info.heading = summary .. "\n\n" .. careerBenefits(current.path)
    info.notice = summary
end

-- The class of a hero with the skills, the items and the officer of this
-- moment. "chosen" are the tracks the hero took and "path" those that count.
-- "level" is 4 for a Master of them, 5 for a Grandmaster, 0 without one.
type Following = Tally & {path: number, level: number, points: {number}, skills: {number}, chosen: number}
local function follow(hero: W.Hero): Following
    local chosen = Careers.path:get(hero)
    if chosen < 0 or chosen > #pathName then chosen = 0 end
    local ranks: {number}, equipped: {number} = {}, {}
    for id = 0, 27 do ranks[id] = hero:rank(id) end
    for id = 0, 255 do equipped[id] = 0 end
    for _, piece in ipairs(hero.worn) do equipped[piece.artifact] = (equipped[piece.artifact] or 0) + 1 end
    local tally = {points = {[0] = 0, 0, 0}, thresholds = {[0] = 0, 0, 0, 0}, shares = {[0] = 0, 0, 0, 0, 0, 0, 0, 0, 0}}
    local deeds = {commander = Careers.officer:get(hero), kills = math.max(0, Careers.credits:get(hero)), equipped = equipped}
    scores(hero.id, hero.level, W.game.rules.skills, ranks, deeds, tally, G.enabled("warfare"))
    local now = standing(chosen, tally.points, tally.thresholds[2], tally.thresholds[3])
    return {
        path = now.path, level = now.level, points = tally.points, skills = ranks, chosen = chosen,
        thresholds = tally.thresholds, shares = tally.shares,
    }
end

local function following(hero: W.Hero): {path: number, level: number}
    if Careers.path:get(hero) <= 0 then return {path = 0, level = 0} end
    return follow(hero)
end

-- The class follows the skills and the regalia. Nobody is asked: a person who
-- chooses the classes keeps the last choice.
local function review(hero: W.Hero)
    local my = follow(hero)
    local chosen = my.chosen
    local person = hero.owner ~= nil and hero.owner.human
    if Careers.one("delay"):get(hero) <= hero.level and not (person and A.enabled(A.ChooseCareer)) then
        chosen = advance(openings(chosen, my), chosen, my.level)
    end
    local now = standing(chosen, my.points, my.thresholds[2], my.thresholds[3])
    Careers.path:set(hero, chosen)
    Careers.one("shownPath"):set(hero, now.path)
    Careers.one("shownLevel"):set(hero, now.level)
end

local function dressed(e: E.Equipped, _: E.EquippedResult)
    if not e.hero.guest and Careers.path:get(e.hero) > 0 then review(e.hero) end
end

-- The title and the points of a hero in a few lines.
local function summary(hero: W.Hero, my: Following): string
    return outline(hero.name, my.chosen, my.level, my)
end

return table.freeze({
    following = following, follow = follow, review = review, dressed = dressed, summary = summary,
    careers = table.freeze(careers), pathName = pathName, explorer = explorer, title = title,
    careerBenefits = careerBenefits, standing = standing, career = Career.paths(career),
})
