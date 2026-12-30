--!strict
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
local Records = require("./class_records")
local weights = require("./weights")
local H, mastery = C.hero, C.mastery

-- Use the same point table as the high-level career rule. The sheet and
-- level offers address each skill by the game's numeric ID.
type Weight = {points: {C.Amount}, track: A.Path}
local careers: {[C.Skill]: Weight} = {}
for i, skill in ipairs(Id.skills) do
    local row = weights[skill]
    careers[i - 1] = {
        points = {row[A.column.warrior], row[A.column.mage], row[A.column.explorer]}, track = row[A.column.path]
    }
end

-- What the skills, the items and the officer bring to the points of a hero.
export type Share = number
local share = table.freeze({
    warriorPoints = 0, magePoints = 1, explorerPoints = 2, warriorMastery = 3, mageMastery = 4, explorerMastery = 5,
    levels = 6, allLevels = 7, badge = 8,
})
-- The points that a career needs before a level offers more skills for it,
-- and before it is worth a rank.
export type Threshold = number
local threshold = table.freeze({advanced = 0, expert = 1, master = 2, grandmaster = 3})

local pathName: {[A.Path]: string} = {
    [A.path.none] = "Unchosen", "Warrior", "Mage", "Battlemage", "Adventurer", "Hunter", "Druid"
}
local professions = {
    "Chaplain", "Pathfinder", "Seeker", "Apostate", "Doomed", "Outlaw", "Raider", "Wanderer", "Enchanter",
}
local paths: {A.Path} = {
    A.path.warrior, A.path.mage, A.path.explorer, A.path.battlemage, A.path.hunter, A.path.druid
}
local thresholds = {10, 20, 35, 58}

local function explorer(hero: C.Hero): boolean
    return A.oneOf(hero, {
        H.cuthbert, H.rion, H.engle, H.elleshar, H.gem, H.melodia, H.daremyth, H.aine, H.fion, H.calid, H.isra,
        H.clavius, H.viDomina, H.nagash, H.damacon, H.gunnar, H.jeddite, H.sephinroth, H.dessa, H.gundula, H.voy,
        H.verdish, H.merist, H.gelare, H.grindan,
    })
end

local function affinity(hero: C.Hero): {number}
    if hero == H.lordHaart then return {-7, 0, 7} end
    if hero == H.adela then return {5, 0, -5} end
    if hero == H.terek or hero == H.zubin then return {1, 1, 0} end
    if A.oneOf(hero, {H.neelam, H.olema, H.ash, H.xsi, H.darkstorn, H.mirlanda, H.brissa, H.labetha}) then
        return {6, -4, 0}
    end
    if A.oneOf(hero, {H.isra, H.clavius, H.viDomina, H.nagash}) then return {2, -4, 2} end
    return {0, 0, 0}
end

local function title(path: A.Path, level: C.Mastery): string
    if path == A.path.none or path == A.path.battlemage or path == A.path.hunter or path == A.path.druid then
        return pathName[path]
    end
    return Skills.rankName[level] .. " " .. pathName[path]
end

local function careerBenefits(path: A.Path): string
    local text = T.advanced_classes.career
    if path == A.path.warrior then return text.warrior() end
    if path == A.path.mage then return text.mage() end
    if path == A.path.battlemage then return text.battlemage() end
    if path == A.path.explorer then return text.adventurer() end
    if path == A.path.hunter then return text.hunter() end
    if path == A.path.druid then return text.druid() end
    return text.unchosen()
end

-- Losing points can suspend a path without forgetting the hero's choice.
-- A second active track always makes a mixed class at Master rank.
type Rank = {path: A.Path, level: C.Mastery}
local function standing(chosen: A.Path, points: {[A.Track]: number}, master: number, grand: number): Rank
    local path: A.Path, level: C.Mastery = A.path.none, mastery.none
    for i = A.track.warrior, A.track.explorer do
        local track = bit32.lshift(1, i)
        if bit32.btest(chosen, track) and points[i] >= master then
            level = if path == A.path.none and points[i] >= grand then mastery.grandmaster else mastery.master
            path = bit32.bor(path, track)
        end
    end
    return {path = path, level = level}
end

type Tally = {
    read points: {[A.Track]: number}, read thresholds: {[Threshold]: number}, read shares: {[Share]: number},
}
type Deeds = {read commander: Records.Role, read kills: number, read equipped: {number}}

local function scores(hero: C.Hero, level: number, limit: number, ranks: {[C.Skill]: C.Mastery}, facts: Deeds,
    info: Tally, joined: boolean)
    for i, base in ipairs(thresholds) do
        local lower = if i > 1 then info.thresholds[i - 2] + 1 else 1
        info.thresholds[i - 1] = if limit < 10 then base else G.measure("limit", base, {
            rank = i + 1, low = lower, high = 996 + i,
        })
    end

    local machines = math.max(ranks[C.skill.siegeBallistics], ranks[C.skill.battlefieldBallistics], ranks[C.skill.firstAid])
    local bias = affinity(hero)
    local tribute = if facts.commander == Records.role.king then facts.kills // 25 else 0
    local easy = A.enabled(A.choice.easierClasses)
    local allowance = if easy then G.measure("reward", 0, {level = level, low = 0, high = 100}) else 0
    local badge = if facts.equipped[C.item.badgeOfCourage] > 0 then 1 else 0
    info.shares[share.levels] = allowance
    info.shares[share.allLevels] = if easy then G.measure("reward", 0, {level = 100, low = 0, high = 100}) else 0
    info.shares[share.badge] = badge

    for i = A.track.warrior, A.track.explorer do
        local base = bias[i + 1] + tribute
        info.shares[i] = base
        local track = bit32.lshift(1, i)
        for id = C.skill.first, C.skill.last do
            if Skills.careerSkill(id, joined) ~= id then continue end
            local rank = if joined and id == C.skill.battlefieldBallistics then machines else ranks[id]
            if rank == mastery.none then continue end
            base += careers[id].points[i + 1]
            if rank >= mastery.master and careers[id].track == track then info.shares[i + share.warriorMastery] += 2 end
        end
        local bonus = 5
        for _, piece in ipairs(Gear.regalia[i]) do
            if facts.equipped[piece] == 0 then bonus = 0 end
        end
        info.points[i] = math.min(10000, base + info.shares[i + share.warriorMastery] + allowance + badge + bonus)
    end
end

-- The paths that add to the chosen one and that the points allow.
type Opening = {read path: A.Path, read level: C.Mastery, read weight: C.Amount}
local function openings(chosen: A.Path, info: Tally): {Opening}
    local open: {Opening} = {}
    for _, path in ipairs(paths) do
        if chosen == path or bit32.band(path, chosen) ~= chosen then continue end
        local option = standing(path, info.points, info.thresholds[threshold.master],
            info.thresholds[threshold.grandmaster])
        if option.path ~= path then continue end
        -- Prefer a Grandmaster specialty, then the best pair of compatible tracks.
        local weight = if option.level == mastery.grandmaster then 50000 else 0
        for i = A.track.warrior, A.track.explorer do
            if bit32.btest(path, bit32.lshift(1, i)) then weight += 10001 + info.points[i] end
        end
        table.insert(open, {path = path, level = option.level, weight = weight})
    end
    return open
end

-- A hero who does not choose takes the best path until the class is complete.
local function advance(open: {Opening}, chosen: A.Path, previous: C.Mastery): A.Path
    local best: Opening? = nil
    for _, option in ipairs(open) do
        if option.weight > (if best then best.weight else 0) then best = option end
    end
    return if best and previous ~= mastery.grandmaster then best.path else chosen
end

local function outline(name: string, chosen: A.Path, level: C.Mastery, info: Tally): string
    local summary = name .. " - " .. title(chosen, level) .. "\n"
    for i = A.track.warrior, A.track.explorer do
        summary ..= pathName[bit32.lshift(1, i)] .. " " .. tostring(info.points[i]) .. "  "
    end
    return summary .. "\nMaster " .. tostring(info.thresholds[threshold.master])
        .. "   Grandmaster " .. tostring(info.thresholds[threshold.grandmaster])
end

-- The class of a hero with the skills, the items and the officer of this
-- moment. "chosen" are the tracks the hero took and "path" those that count.
-- "level" tells a Master of them from a Grandmaster.
type Following = Tally & {
    path: A.Path, level: C.Mastery, points: {[A.Track]: number}, skills: {[C.Skill]: C.Mastery}, chosen: A.Path,
}
local function follow(hero: W.Hero, path: A.Path?): Following
    local chosen = path or Careers.path:get(hero)
    if chosen < A.path.none or chosen > #pathName then chosen = A.path.none end
    local ranks: {[C.Skill]: C.Mastery}, equipped: {number} = {}, {}
    for i, rank in ipairs(hero.ranks) do ranks[i - 1] = rank end
    for id = C.item.first, 255 do equipped[id] = 0 end
    for _, id in ipairs(hero.outfit) do equipped[id] = (equipped[id] or 0) + 1 end
    local tally = {
        points = {[A.track.warrior] = 0, 0, 0}, thresholds = {[threshold.advanced] = 0, 0, 0, 0},
        shares = {[share.warriorPoints] = 0, 0, 0, 0, 0, 0, 0, 0, 0}
    }
    local deeds = {commander = Careers.officer:get(hero), kills = math.max(0, Careers.credits:get(hero)), equipped = equipped}
    scores(hero.id, hero.level, W.game.rules.skills, ranks, deeds, tally, G.enabled("warfare"))
    local now = standing(chosen, tally.points, tally.thresholds[threshold.master],
        tally.thresholds[threshold.grandmaster])
    return {
        path = now.path, level = now.level, points = tally.points, skills = ranks, chosen = chosen,
        thresholds = tally.thresholds, shares = tally.shares,
    }
end

local function following(hero: W.Hero): Rank
    if Careers.path:get(hero) <= A.path.none then return {path = A.path.none, level = mastery.none} end
    return follow(hero)
end

-- The title and the points of a hero in a few lines.
local function summary(hero: W.Hero, my: Following): string
    return outline(hero.name, my.chosen, my.level, my)
end

local function stand(hero: W.Hero, chosen: A.Path): Career.Standing
    local my = follow(hero, chosen)
    return {
        chosen = my.chosen, path = my.path, level = my.level,
        title = if my.path ~= A.path.none then title(my.path, my.level)
            elseif explorer(hero.id) then professions[hero.profession // 2 + 1] else "",
        about = summary(hero, my) .. "\n\n" .. careerBenefits(my.path),
    }
end

-- With an option of the game the player decides.
local function choose(hero: W.Hero, now: Career.Standing, ask: boolean): A.Path
    local my = follow(hero, now.chosen)
    local open = openings(now.chosen, my)
    if not (A.enabled(A.choice.chooseCareer) and hero.owner and hero.owner.human) then
        return advance(open, now.chosen, now.level)
    end
    if not ask or #open == 0 then return now.chosen end
    local options: {Career.Option} = {}
    for _, option in ipairs(open) do
        local line = title(option.path, option.level)
        for i = A.track.warrior, A.track.explorer do
            if bit32.btest(option.path, bit32.lshift(1, i)) then
                line ..= " " .. tostring(my.points[i]) .. "/" .. tostring(my.thresholds[threshold.master])
            end
        end
        table.insert(options, {path = option.path, label = line})
    end
    local text = T.advanced_classes.career
    local selected = Career.choose(hero, text.choose({hero = hero.name}), options, text.nextLevel(), {
        {levels = 2, label = text.waitLevels({levels = 2})},
        {levels = 5, label = text.waitLevels({levels = 5})},
        {levels = 1000, label = text.keepChoice()},
    })
    return if selected == A.path.none then now.chosen else selected
end

-- The skills that a level may raise above Expert, as bits. A class gives
-- them up to its own rank, one option of the game all of them.
local function promotable(hero: W.Hero): number
    local my, bits = follow(hero), 0
    local open, joined = A.enabled(A.choice.openMastery), G.enabled("warfare")
    for id = C.skill.first, C.skill.last do
        local rank, track = my.skills[id], careers[Skills.careerSkill(id, joined)].track
        local eligible = (track == A.path.none or bit32.btest(track, my.path)) and rank < my.level
        if rank >= mastery.expert and rank < mastery.grandmaster and (open or eligible) then
            bits = bit32.bor(bits, bit32.lshift(1, id))
        end
    end
    return bits
end

return table.freeze({
    share = share, threshold = threshold,
    following = following, follow = follow, summary = summary,
    careers = table.freeze(careers), pathName = pathName, explorer = explorer, title = title,
    careerBenefits = careerBenefits, standing = standing, stand = stand, choose = choose, promotable = promotable,
})
