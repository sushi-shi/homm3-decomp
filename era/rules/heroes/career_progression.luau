--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Id = require("../api/ids")
local A = require("./career_basics")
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
    if hero == 4 then return {-7, 0, 7} end
    if hero == 9 then return {5, 0, -5} end
    if hero == 107 or hero == 108 then return {1, 1, 0} end
    if A.oneOf(hero, {35, 59, 61, 77, 95, 120, 137, 139}) then return {6, -4, 0} end
    if A.oneOf(hero, {69, 70, 78, 79}) then return {2, -4, 2} end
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

local function scores(hero: number, level: number, limit: number, ranks: {number}, facts: E.ClassFacts,
    info: E.ClassInfo, joined: boolean)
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

local function choose(name: string, facts: E.ClassFacts, info: E.ClassInfo, command: E.HeroCommandResult,
    interactive: boolean, answer: number, previous: number): number
    local chosen = facts.chosen
    local manual = A.enabled(A.ChooseCareer) and facts.human
    local master, grand = info.thresholds[2], info.thresholds[3]
    local preferred, best = 0, 0
    for _, path in ipairs(paths) do
        if chosen == path or bit32.band(path, chosen) ~= chosen then continue end
        local option = standing(path, info.points, master, grand)
        if option.path ~= path then continue end

        -- Prefer a Grandmaster specialty, then the best pair of compatible tracks.
        local weight = if option.level == 5 then 50000 else 0
        local line = title(path, option.level)
        for i = 0, 2 do
            if bit32.btest(path, bit32.lshift(1, i)) then
                weight += 10001 + info.points[i]
                line ..= " " .. tostring(info.points[i]) .. "/" .. tostring(master)
            end
        end
        if weight > best then
            best = weight
            preferred = path
        end
        if manual and interactive then
            local row = command.choices[command.count]
            row.path = path
            row.label = line
            command.count += 1
        end
    end
    if not manual and preferred ~= 0 and previous ~= 5 then chosen = preferred end
    if command.count == 0 then return chosen end

    local text = T.advanced_classes.career
    for _, delay in ipairs({2, 5, 1000, 1}) do
        local row = command.choices[command.count]
        row.delay = delay
        row.label = if delay == 1000 then text.keepChoice()
            elseif delay == 1 then text.nextLevel()
            else text.waitLevels({levels = delay})
        command.count += 1
    end
    command.cancel = command.count - 1
    if answer == 0 then
        command.action = "choose"
        command.prompt = text.choose({hero = name})
    elseif answer > 0 and answer <= command.count then
        local row = command.choices[answer - 1]
        if row.path ~= 0 then chosen = row.path end
        command.delay = row.delay
    else
        command.action = "pass"
    end
    return chosen
end

-- A sheet only projects the current choice. A command may promote or delay.
local function career(hero: number, name: string, level: number, limit: number, ranks: {number},
    facts: E.ClassFacts, info: E.ClassInfo, command: E.HeroCommandResult?, interactive: boolean?, answer: number?)
    local joined = G.enabled("warfare")
    scores(hero, level, limit, ranks, facts, info, joined)

    -- Only a class active before this level unlocks its higher offers.
    local master, grand = info.thresholds[2], info.thresholds[3]
    local before = standing(facts.chosen, info.points, master, grand)
    local open = A.enabled(A.OpenMastery)
    for id = 0, 27 do
        local track = careers[Skills.careerSkill(id, joined)].track
        local eligible = (track == 0 or bit32.btest(track, before.path)) and ranks[id] < before.level
        info.permitted[id] = ranks[id] >= 3 and ranks[id] < 5 and (open or eligible)
    end
    local chosen = facts.chosen
    if command and not facts.wait then
        chosen = choose(name, facts, info, command, interactive == true, answer or 0, before.level)
    end
    local current = standing(chosen, info.points, master, grand)
    info.chosen = chosen
    info.path = current.path
    info.level = current.level
    info.promoted = current.level > facts.standing or bit32.btest(current.path, bit32.bnot(facts.path))
    info.oldIcons = A.enabled(A.ClassicIcons)
    if current.path ~= 0 then
        info.title = title(current.path, current.level)
    elseif explorer(hero) then
        info.title = professions[facts.profession // 2 + 1]
    end
    local summary = name .. " - " .. title(chosen, current.level) .. "\n"
    for i = 0, 2 do
        summary ..= pathName[bit32.lshift(1, i)] .. " " .. tostring(info.points[i]) .. "  "
    end
    summary ..= "\nMaster " .. tostring(master) .. "   Grandmaster " .. tostring(grand)
    info.heading = summary .. "\n\n" .. careerBenefits(current.path)
    info.notice = summary
end

return table.freeze({
    careers = table.freeze(careers), pathName = pathName, explorer = explorer, title = title,
    careerBenefits = careerBenefits, standing = standing, career = career,
})
