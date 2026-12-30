--!strict
local E = require("../api/events")
local Career = require("../api/career")
local C = require("../api/catalog")
local W = require("../api/world")
local words = require("../api/text").lantern_guild

local roadwarden, stargazer = 11, 12
local defense, knowledge = C.primary.defense, C.primary.knowledge

local function scores(hero: W.Hero): (number, number)
    local watch = hero:rank(C.skill.logistics) + hero:rank(C.skill.scouting)
    local chart = hero:rank(C.skill.wisdom) + hero:rank(C.skill.mysticism)
    if hero:wears(C.item.spyglass) then watch += 2 end
    if hero:wears(C.item.charmOfMana) then chart += 2 end
    return watch, chart
end

-- The post is for life. Only the rank depends on today's equipment.
local function stand(hero: W.Hero, post: number): Career.Standing
    local watch, chart = scores(hero)
    local score = if post == roadwarden then watch elseif post == stargazer then chart else 0
    local rank = math.min(2, score // 2)
    local title = if post == roadwarden then words.warden() elseif post == stargazer then words.reader() else ""
    if title ~= "" and rank ~= 1 then
        title = if rank == 0 then words.suspended({title = title}) else words.veteran({title = title})
    end
    local status = words.status({hero = hero.name, title = if title == "" then words.unpledged() else title})
    return {
        chosen = post, path = if rank == 0 then 0 else post, level = rank, title = title,
        about = words.book({status = status, watch = watch, chart = chart}),
    }
end

local function choose(hero: W.Hero, now: Career.Standing, ask: boolean): number
    local watch, chart = scores(hero)
    if now.chosen ~= 0 or math.max(watch, chart) < 2 then return now.chosen end
    if hero.owner and not hero.owner.human then return if watch >= chart then roadwarden else stargazer end
    if not ask then return 0 end
    local options: {Career.Option} = {}
    if watch >= 2 then table.insert(options, {path = roadwarden, label = words.watch()}) end
    if chart >= 2 then table.insert(options, {path = stargazer, label = words.chart()}) end
    return Career.choose(hero, words.offer({hero = hero.name}), options, words.later())
end

local rules: Career.Rules = {stand = stand, choose = choose}

-- Every fourth level brings a primary skill, for a senior every second one.
local function lesson(e: E.LevelGained, r: E.LevelGainedResult)
    local hero = e.hero
    local now = Career.stand(rules, hero)
    if e.setup or not hero.owner or now.path == 0 then return end
    local stat = if now.path == roadwarden then defense else knowledge
    if e.level % (if now.level == 2 then 2 else 4) == 0 and hero:improve(stat, 1) then
        r.note = "  " .. (if stat == defense then words.watch() else words.chart())
    end
end

local career = Career.bind(rules)
return table.freeze({
    prepared = career.prepared, morning = career.morning, gained = career.gained, settled = career.settled,
    opened = career.opened, title = career.title, inspect = career.inspect, lesson = lesson,
})
