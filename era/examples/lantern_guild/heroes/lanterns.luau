--!strict
local E = require("../api/events")
local Career = require("../api/career")
local C = require("../api/catalog")
local words = require("../api/text").lantern_guild

local roadwarden, stargazer = 11, 12
local defense, knowledge = C.primary.defense, C.primary.knowledge

local function post(hero: Career.Hero, info: E.ClassInfo, review: Career.Review?)
    local skills, gear = hero.ranks, hero.facts.equipped
    local watch = skills[C.skill.logistics] + skills[C.skill.scouting]
    local chart = skills[C.skill.wisdom] + skills[C.skill.mysticism]
    if gear[C.item.spyglass] > 0 then watch += 2 end
    if gear[C.item.charmOfMana] > 0 then chart += 2 end

    -- Keep the post for life. Only the rank depends on today's equipment.
    local chosen = hero.facts.chosen
    if chosen ~= roadwarden and chosen ~= stargazer then chosen = 0 end
    if review and chosen == 0 and math.max(watch, chart) >= 2 then
        if not hero.facts.human then
            chosen = if watch >= chart then roadwarden else stargazer
        elseif review.interactive then
            local options: {Career.Option} = {}
            if watch >= 2 then table.insert(options, {path = roadwarden, label = words.watch()}) end
            if chart >= 2 then table.insert(options, {path = stargazer, label = words.chart()}) end
            chosen = Career.choose(review, words.offer({hero = hero.name}), options, words.later())
        end
    end

    local score = if chosen == roadwarden then watch elseif chosen == stargazer then chart else 0
    local rank = math.min(2, score // 2)
    Career.promote(hero, info, chosen, rank)
    if chosen ~= 0 then
        local title = if chosen == roadwarden then words.warden() else words.reader()
        info.title = if rank == 0 then words.suspended({title = title})
            elseif rank == 2 then words.veteran({title = title}) else title
    end
    info.notice = words.status({hero = hero.name, title = if chosen == 0 then words.unpledged() else info.title})
    info.heading = words.book({status = info.notice, watch = watch, chart = chart})
end

local function lesson(e: E.HeroLevel, r: E.HeroLevelResult)
    local active = e.leader.career
    if active.path ~= roadwarden and active.path ~= stargazer then return end
    local interval = if active.level == 2 then 2 else 4
    local stat = if active.path == roadwarden then defense else knowledge
    if e.level % interval == 0 and e.room[stat] > 0 then
        r.action = "grant"
        r.gains[stat] = 1
        r.note = "  " .. (if stat == defense then words.watch() else words.chart())
    end
end

return Career.paths(post, lesson)
