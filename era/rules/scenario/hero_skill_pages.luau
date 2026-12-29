--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")

type Numbers = {read [number]: number}

local function learned(levels: Numbers, order: Numbers, warfare: number): {number}
    local ids: {number} = {}
    local skill = C.skill
    for id = 0, #levels - 1 do
        local machine = id == skill.ballistics or id == skill.artillery or id == skill.firstAid
        if levels[id] > 0 and (warfare == 0 or id == warfare or not machine) then
            table.insert(ids, id)
        end
    end
    -- Unplaced skills follow the ones with a preferred position. Ties follow skill ID.
    table.sort(ids, function(a: number, b: number): boolean
        local first = if order[a] > 0 then order[a] else 29
        local second = if order[b] > 0 then order[b] else 29
        return if first == second then a < b else first < second
    end)
    return ids
end

local function pageable(): boolean
    local limit = W.game.rules.skills
    return G.enabled("secondary_skills_scrolling") or G.enabled("hidden_skills") or (limit > 8 and limit ~= 10)
end

local function policy(_: E.Configuring, _r: E.ConfiguringResult)
    if pageable() then W.game.rules.skillPages = 4 end
end

local function sheet(e: E.HeroSheet, r: E.HeroSheetResult)
    if r.layout or e.places == 0 or e.view == "career" or e.view == "details" or e.view == "officer" then return end
    local ids: {number} = {}
    if e.view == "level" then
        for i = 0, e.offers - 1 do
            table.insert(ids, e.choices[i])
        end
    else
        ids = learned(e.mastery, e.order, e.warfare)
    end
    r.layout = true
    r.total = #ids
    r.pages = 1
    if (e.view == "hero" or e.view == "preview") and e.pageLimit > 1 then
        r.pages = math.clamp(math.ceil(#ids / e.places), 1, e.pageLimit)
    end
    r.page = e.requested % r.pages
    local offset = r.page * e.places
    for i = 0, math.min(e.places, #ids - offset) - 1 do
        local slot = r.slots[i]
        slot.skill = ids[offset + i + 1]
        slot.rank = if e.view == "level" then e.promotions[i] else e.ranks[slot.skill]
    end
end

local function arrows(_: E.ScreenOpened, _r: E.ScreenOpenedResult)
    if not pageable() then return end
    local text = T.secondary_skills_scrolling
    local up = W.ui:button("previous_skills", "ScrollUp.def", 302, 277)
    if up then up.hint, up.help = text.previousPage(), text.previousPage() end
    local down = W.ui:button("next_skills", "ScrollDown.def", 302, 325)
    if down then down.hint, down.help = text.nextPage(), text.nextPage() end
end

local function turnPage(e: E.Clicked, r: E.ClickedResult)
    if (e.button ~= "previous_skills" and e.button ~= "next_skills") or e.ctrl or e.shift or e.alt then return end
    r.handled = W.ui:turnPage(if e.button == "next_skills" then 1 else -1)
end

local function picture(hero: W.Hero, id: number): number
    return 3 * (id + 1) + math.clamp(hero:skill(id), 1, 3) - 1
end

-- The experience icon of the hero screen lists the skills that do not fit
-- on it, eight at a time. Shift moves the last skill to the front, Ctrl
-- offers each hidden one for one in sight.
local function hidden(e: E.Clicked, r: E.ClickedResult)
    local ui, hero, text = W.ui, e.hero, T.hidden_skills
    if not hero or hero.owner ~= e.player or ui.held >= 0 or (e.shift and e.ctrl) then return end
    if not (e.shift or e.ctrl or e.alt) and hero.trains then return end
    r.handled = true
    local ids = table.clone(hero.skillOrder)
    local shown = if W.game.rules.skills >= 10 then 10 else 8
    if e.shift then
        if #ids > 1 then
            table.insert(ids, 1, table.remove(ids) :: number)
            hero:arrangeSkills(ids)
        end
    elseif e.ctrl then
        if #ids <= shown then
            ui:message(text.cannotSwap())
            return
        end
        -- Do not offer back at once what an exchange has just hidden.
        local slot = 1
        for skill = 0, 27 do
            local at = table.find(ids, skill)
            if not at or at <= shown or slot > shown then continue end
            local current = ids[slot]
            if ui:ask(text.exchange({current = G.name("skill", current), replacement = G.name("skill", skill)}),
                {C.picture.skill, picture(hero, skill), C.picture.skill, picture(hero, current)}) then
                ids[slot], ids[at] = skill, current
                hero:arrangeSkills(ids)
                slot += 1
            end
        end
    elseif #ids <= shown then
        ui:message(text.none({hero = hero.name}))
    else
        for first = shown + 1, #ids, 8 do
            local pictures: {number} = {}
            for i = first, math.min(#ids, first + 7) do
                table.insert(pictures, C.picture.skill)
                table.insert(pictures, picture(hero, ids[i]))
            end
            ui:message(text.title({hero = hero.name}), pictures)
        end
    end
end

return table.freeze({policy = policy, sheet = sheet, arrows = arrows, turnPage = turnPage, hidden = hidden})
