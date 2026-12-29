--!strict
local E = require("./events")

-- A sheet projects the saved path. A review can also choose a new one.
export type Hero = {
    read id: number, read name: string, read level: number, read limit: number,
    read ranks: {number}, read facts: E.ClassFacts,
}
export type Review = {
    read interactive: boolean, read answer: number, read result: E.HeroCommandResult,
}
export type Option = {read path: number, read label: string}
export type Delay = {read levels: number, read label: string}

-- The host repeats this call with the selected row. Cancel always asks
-- again next level. Returning zero leaves the current choice in place.
local function choose(review: Review, prompt: string, options: {Option}, later: string, delays: {Delay}?): number
    if not review.interactive or #options == 0 then return 0 end
    local r = review.result
    for _, option in ipairs(options) do
        local row = r.choices[r.count]
        row.path = option.path
        row.label = option.label
        r.count += 1
    end
    if delays then
        for _, delay in ipairs(delays) do
            local row = r.choices[r.count]
            row.delay = delay.levels
            row.label = delay.label
            r.count += 1
        end
    end
    r.cancel = r.count
    r.choices[r.cancel].delay = 1
    r.choices[r.cancel].label = later
    r.count += 1
    if review.answer == 0 then
        r.action = "choose"
        r.prompt = prompt
        return 0
    end
    if review.answer > r.count then
        r.action = "pass"
        return 0
    end
    local row = r.choices[review.answer - 1]
    r.delay = row.delay
    return row.path
end

-- A zero level suspends the benefits without forgetting the hero's choice.
-- A combined path may grant only some of its tracks while equipment is off.
local function promote(hero: Hero, info: E.ClassInfo, chosen: number, level: number, active: number?, gained: boolean?)
    local path = if level == 0 then 0 else active or chosen
    info.chosen = chosen
    info.path = path
    info.level = level
    local changed = if gained == nil then path ~= hero.facts.path else gained
    info.promoted = level > hero.facts.standing or (path ~= 0 and changed)
end

local function inspect(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.screen == "hero" and e.hero >= 0 and e.down and e.device == "right"
        and (e.role == "name" or e.role == "classLabel") then
        r.action = "career"
        r.selection = 4
    end
end

-- Bind sheet, command, level and inspect to their respective events.
-- The optional lesson sees the newly reviewed path before skill selection.
local function paths(resolve: (Hero, E.ClassInfo, Review?) -> (), lesson: ((E.HeroLevel, E.HeroLevelResult) -> ())?)
    local function sheet(e: E.HeroSheet, r: E.HeroSheetResult)
        if e.view ~= "career" or e.id < 0 then return end
        resolve({
            id = e.id, name = e.hero, level = e.level, limit = e.limit,
            ranks = e.ranks, facts = e.career,
        }, r.career, nil)
    end

    local function command(e: E.HeroCommand, r: E.HeroCommandResult)
        if e.control ~= "career" or e.view ~= "career" then return end
        if e.phase ~= "start" and (e.phase ~= "input" or not e.interactive or e.amount == 0) then return end
        r.action = "advance"
        local review: Review? = nil
        if not e.career.wait then
            review = {interactive = e.interactive, answer = if e.phase == "input" then e.amount else 0, result = r}
        end
        resolve({
            id = e.hero, name = e.name, level = e.level, limit = e.limit,
            ranks = e.ranks, facts = e.career,
        }, r.career, review)
    end

    local function level(e: E.HeroLevel, r: E.HeroLevelResult)
        if not e.career or not e.started then return end
        if e.phase == "lessons" and lesson then
            lesson(e, r)
        elseif e.phase == "learned" then
            r.action = "review"
        end
    end

    return table.freeze({sheet = sheet, command = command, level = level, inspect = inspect})
end

return table.freeze({paths = paths, promote = promote, choose = choose})
