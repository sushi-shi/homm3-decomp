--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local words = T.espionage

local goods = {
    words.wood, words.mercury, words.ore, words.sulfur,
    words.crystal, words.gems, words.gold, words.mithril,
}

local function resource(id: number): string
    return goods[id + 1]()
end

local function notice(r: E.HeroAssignmentResult, text: string)
    r.box.kind = "message"
    r.box.text = text
end

local function picture(r: E.HeroAssignmentResult, slot: number, kind: number, number: number)
    local icon = r.box.pictures[slot]
    icon.kind = kind
    icon.number = number
end

local spellLevels = {
    1, 2, 2, 1, 2, 1, 5, 4, 5, 4,
    2, 3, 3, 3, 3, 1, 2, 2, 5, 4,
    3, 3, 4, 4, 2, 3, 4, 1, 3, 4,
    2, 1, 1, 3, 3, 1, 5, 1, 4, 3,
    4, 1, 1, 1, 2, 2, 1, 2, 4, 3,
    4, 2, 3, 1, 1, 4, 4, 0, 4, 4,
    3, 3, 2, 3, 2, 4, 5, 5, 5, 5,
}

local function vulnerable(t: E.TownTarget, id: number): boolean
    if not t.built[id] then return false end
    -- Protect forts, taverns, the village hall and Grail. Only remove the
    -- highest level of a guild, hall or upgraded dwelling.
    if id < 5 then return id == 4 or not t.built[id + 1] end
    if id == 5 or (id >= 7 and id <= 10) or id == 20 or (id >= 26 and id < 30) then return false end
    if id == 11 or id == 12 or id == 14 or id == 18 or id == 24 then return not t.built[id + 1] end
    if id >= 30 and id < 37 then return not t.built[id + 7] end
    return true
end

local function travel(guarding: boolean): number
    return if guarding then 1 else G.measure("duration", 0, {low = 1})
end

local function exposure(t: E.TownTarget, attempts: number): number
    local score = 5 * t.fort + 16 * math.max(0, attempts - 1) - 2 * t.success
    if t.guard and t.guardElapsed >= travel(true) then score += 30 end
    if t.affiliation == t.town then score -= 10 end
    for _ = 1, 5 do score += G.roll(1, 21) end
    return math.clamp(score, 1, 100)
end

-- The spy has committed to the order before the town discloses its target.
local function resolve(e: E.HeroAssignment, r: E.HeroAssignmentResult)
    local t = e.target
    local o = r.outcome
    o.success = t.success
    o.slot = -1
    o.demolish = -1
    local today = if t.sameDay then t.attempts else 0
    o.recordAttempts = e.task ~= "report"
    o.attempts = if o.recordAttempts then math.min(1000000, today + 1) else today
    o.exposure = exposure(t, o.attempts)
    local level = if t.spell < 0 then 0 else spellLevels[t.spell + 1]
    local threshold = if e.task == "report" then 95 elseif e.task == "scroll" then 90 - 10 * level else 90
    if o.exposure > threshold then
        o.lost = true
        o.attempts = 0
        notice(r, words.exposed())
        return
    end

    if e.task == "report" then
        o.resources = e.neutral or o.exposure <= 80
        return
    elseif e.task == "resource" then
        local bonus = t.success * (if t.index == C.resource.gold then 100 else 1)
        o.amount = math.min(t.available, (t.available // 10 + bonus) // 2)
        if o.amount == 0 then
            notice(r, words.theftFailed())
            return
        end
        notice(r, words.theft({amount = o.amount, resource = resource(t.index)}))
        picture(r, 0, t.index, o.amount)
    elseif e.task == "scroll" then
        if level == 0 then
            notice(r, words.scrollFailed())
            return
        end
        o.copied = true
        notice(r, words.copied({spell = G.name("spell", t.spell)}))
        picture(r, 0, 8, C.item.spellScroll)
        picture(r, 1, 9, t.spell)
    elseif e.task == "garrison" then
        o.slot = G.roll(0, 6)
        local count = t.counts[o.slot]
        local tier = t.tiers[o.slot]
        if count > 1 and tier > 0 then
            o.amount = G.measure("power", 0, {rank = t.success, level = tier, high = count - 1})
        end
        o.left = count - o.amount
        if o.amount == 0 then
            notice(r, words.garrisonFailed())
            return
        end
        notice(r, words.garrisonKilled({count = o.amount}))
        picture(r, 0, 21, t.units[o.slot])
    elseif e.task == "dwelling" then
        o.amount = G.measure("growth", 0, {rank = t.success, level = t.index + 1, high = t.available})
        if o.amount == 0 then
            notice(r, words.dwellingFailed())
            return
        end
        notice(r, words.dwellingKilled({count = o.amount, level = t.index + 1}))
    elseif e.task == "sabotage" then
        local targets: {number} = {}
        if o.exposure <= 60 then
            for i = 0, #t.built - 1 do
                if vulnerable(t, i) then table.insert(targets, i) end
            end
        end
        if #targets == 0 then
            notice(r, words.sabotageFailed())
            return
        end
        o.demolish = targets[G.roll(0, #targets - 1) + 1]
        notice(r, words.sabotaged({town = e.name}))
        picture(r, 0, 22 + t.town, o.demolish)
    else
        return
    end
    o.success = math.min(1000000, o.success + 1)
end

local function list(survey: E.TownSurvey, skills: boolean): string
    local items = if skills then survey.skills else survey.items
    local names: {string} = {}
    for i = 0, #items - 1 do
        if items[i] ~= "" then table.insert(names, items[i]) end
    end
    return if #names == 0 then words.none() else table.concat(names, ", ")
end

local function report(e: E.HeroAssignment, r: E.HeroAssignmentResult)
    local survey = e.survey
    local values = survey.values
    if survey.kind == "treasury" then
        if not survey.revealed then
            notice(r, words.treasuryFailed())
            return
        end
        local text = words.treasury()
        for i = 0, #values - 1 do
            text ..= "\n" .. words.funds({amount = values[i], resource = resource(i)})
        end
        notice(r, text)
    elseif survey.kind == "building" then
        local building = survey.building
        if building == 20 or (building >= 27 and building <= 29) then return end
        notice(r, words.completed({town = e.name}))
        picture(r, 0, 22 + e.town, building)
    elseif survey.kind == "guild" then
        local text = words.mageGuild()
        for i = 0, survey.guild - 1 do
            text ..= "\n" .. words.level({level = i + 1})
            local count = 5 - i + (if survey.library then 1 else 0)
            for slot = 0, count - 1 do
                local spell = survey.spells[i * 6 + slot]
                text ..= if slot == 0 then " - " else ", "
                text ..= if spell == "" then words.none() else spell
            end
        end
        notice(r, text)
    elseif survey.kind == "garrison" or survey.kind == "visitor" then
        local stats = words.stats({attack = values[1], defense = values[2], power = values[3], knowledge = values[4]})
        local role = if survey.kind == "garrison" then words.garrisonHero() else words.visitor()
        notice(r, words.hero({hero = survey.name, level = values[0], role = role, stats = stats}))
        r.follow[0] = words.skills({skills = list(survey, true)})
        r.follow[1] = words.artifacts({artifacts = list(survey, false)})
    end
end

return table.freeze({notice = notice, resource = resource, travel = travel, resolve = resolve, report = report})
