--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")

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
    local limit = G.limit("skills", 8)
    return G.enabled("secondary_skills_scrolling") or G.enabled("hidden_skills") or (limit > 8 and limit ~= 10)
end

local function policy(_: E.Scenario, r: E.ScenarioResult)
    if pageable() then r.skillPages = 4 end
    local dialog = r.levelDialog
    dialog.skipFrom = 4
    dialog.doubleClick = 300
    dialog.space = true
    dialog.portrait = true
    dialog.ctrl = true
    dialog.announceFirst = true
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

-- Several features grant these controls. Give their buttons and clicks one common owner.
local function ownsControls(): boolean
    if G.enabled("secondary_skills_scrolling") then
        return G.feature() == "secondary_skills_scrolling"
    elseif G.enabled("hidden_skills") then
        return G.feature() == "hidden_skills"
    else
        return pageable()
    end
end

local function arrows(e: E.ScreenControls, r: E.ScreenControlsResult)
    if e.screen ~= "hero" or r.count + 2 > e.room or not ownsControls() then return end
    local text = T.secondary_skills_scrolling
    for i = 0, 1 do
        local button = r.items[r.count]
        button.name = if i == 0 then "previous_skills" else "next_skills"
        button.sprite = if i == 0 then "ScrollUp.def" else "ScrollDown.def"
        button.hint = if i == 0 then text.previousPage() else text.nextPage()
        button.help = button.hint
        button.x = 302
        button.y = 277 + i * 48
        button.width = 12
        button.height = 44
        button.optional = true
        r.count += 1
    end
end

local function turnPage(e: E.HeroCommand, r: E.HeroCommandResult)
    if e.view ~= "hero" or e.control ~= "button" or e.phase ~= "start" or e.down or e.right
        or e.ctrl or e.shift or e.alt or e.held >= 0 or not ownsControls() then return end
    if e.button == "previous_skills" then
        r.page = -1
    elseif e.button == "next_skills" then
        r.page = 1
    else
        return
    end
    r.action = "page"
end

local function picture(e: E.HiddenSkill, id: number): number
    return 3 * (id + 1) + math.clamp(e.level[id], 1, 3) - 1
end

local function hidden(e: E.HiddenSkill, r: E.HiddenSkillResult)
    -- Aliases have already been suppressed. The count is the size of one visible page.
    local text = T.hidden_skills
    local ids = learned(e.level, e.order, 0)
    if e.click == "list" then
        if #ids <= e.count then
            r.text = text.none({hero = e.hero})
            return
        end
        local offset = e.count + e.step * 8
        r.text = text.title({hero = e.hero})
        for i = 0, math.min(8, #ids - offset) - 1 do
            r.pictures[i] = picture(e, ids[offset + i + 1])
        end
        r.more = offset + 8 < #ids
    elseif e.click == "rotate" then
        if #ids < 2 then return end
        local ordered = 0
        for _, id in ipairs(ids) do
            if e.order[id] > 0 then ordered += 1 end
        end
        -- Move the last skill to the front, preserving the number of ordered slots.
        for i = 1, #ids do
            local id = if i == 1 then ids[#ids] else ids[i - 1]
            r.order[id] = if i <= math.min(ordered, 10) then i else 0
        end
    else
        r.text = text.cannotSwap()
        if e.slot > e.count or e.slot > #ids then return end
        local candidate = table.find(ids, e.step)
        if not candidate or candidate <= e.count then return end
        r.found = true
        r.other = ids[e.slot]
        r.pictures[0] = picture(e, e.step)
        r.pictures[1] = picture(e, r.other)
        r.text = text.exchange({current = e.names[r.other], replacement = e.names[e.step]})
    end
end

return table.freeze({policy = policy, sheet = sheet, arrows = arrows, turnPage = turnPage, hidden = hidden})
