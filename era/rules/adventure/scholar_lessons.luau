--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Site = require("./site_codes")
local A = require("./site_offers")

local function scan(e: E.MapScan, r: E.MapScanResult)
    if e.stage ~= "convert" then return end
    r.count = 1
    r.kinds[0] = Site.obelisk
end

local function instructor(e: E.MapSite, r: E.MapSiteResult)
    if e.stage ~= "convert" or e.object ~= Site.obelisk then return end
    local chance = G.measure("chance", 0)
    if A.percentile(chance) > chance then return end
    r.action = "scholar"
    -- The four primary attributes precede the secondary skills.
    local topic = G.roll(0, 31)
    r.lesson = if e.land and topic == 4 + C.skill.navigation then 4 + C.skill.logistics else topic
end

local function icon(picture: E.Picture, lesson: E.SiteLesson, rank: number)
    if lesson.kind == "primary" then
        A.picture(picture, A.attack + lesson.topic, 1)
    elseif lesson.kind == "secondary" then
        A.picture(picture, A.skill, 3 * lesson.topic + 2 + math.clamp(rank, 1, 3))
    else
        A.picture(picture, A.spell, lesson.topic)
    end
end

local function subject(e: E.AdventureQuery, r: E.AdventureQueryResult)
    local site = e.offer
    if site.visit.object ~= Site.scholar or e.purpose ~= "popup" or not site.used or site.lesson.kind == "none" then return end
    r.handled = true
    r.hint = T.scholars.subject({subject = site.lesson.name})
    icon(r.picture, site.lesson, 3)
end

local function tutor(e: E.AdventureUse, r: E.AdventureUseResult)
    local site, lesson = e.offer, e.offer.lesson
    if site.visit.object ~= Site.scholar or lesson.kind == "none" then return end
    local text = T.scholars
    r.mode = "refuse"
    if lesson.blocked then
        r.text = text.refused()
        return
    end

    r.see = true
    local tuition, level = 250, 0
    local reason = ""
    if lesson.kind == "secondary" then
        tuition = 500
        if lesson.mastery >= 3 then
            reason = text.mastered()
        elseif lesson.mastery == 0 and lesson.full then
            reason = text.full()
        end
    elseif lesson.kind == "spell" then
        local spell = site.spells[0]
        level = spell.level
        tuition = if level ~= 0 then 200 else 0
        if not site.book then
            reason = text.bookRequired()
        elseif spell.known then
            reason = text.known()
        elseif site.wisdom < level - 2 then
            reason = text.wisdomRequired()
        end
    elseif lesson.full then
        reason = text.maximum()
    end

    local quote = G.measure("cost", tuition, {rank = lesson.mastery, level = level})
    local cost = quote * (100 - lesson.discount) // 100
    if reason == "" and site.visit.wallet.resources[C.resource.gold] < cost then reason = text.poor() end
    icon(r.pictures[0], lesson, lesson.mastery + 1)
    A.picture(r.pictures[1], C.resource.gold, cost)
    local title = text.lesson({subject = lesson.name, gold = cost})
    if reason ~= "" then
        r.text = title .. "\n\n" .. reason
        return
    end

    r.text = title
    local change = A.offer(r, "confirm")
    change.mark = "lesson"
    change.payment.change[C.resource.gold] = -cost
    if lesson.kind == "primary" then
        change.primary[lesson.topic] = 1
    elseif lesson.kind == "secondary" then
        change.promote = true
    else
        change.teach = "first"
    end
end

local function witch(e: E.AdventureUse, r: E.AdventureUseResult)
    local visit, lesson = e.offer.visit, e.offer.lesson
    if visit.object ~= Site.witchHut or e.companion.status == "alive" or lesson.kind ~= "secondary" then return end
    local text = T.witch_huts
    local skill = lesson.name
    icon(r.pictures[0], lesson, if lesson.mastery == 1 then 2 else lesson.mastery)
    if lesson.mastery == 0 then
        if lesson.full then
            r.mode = "refuse"
            r.text = text.full({skill = skill})
            return
        end
        A.offer(r, "confirm").promote = true
        r.options[0].again = true
        r.text = text.basic({skill = skill})
    elseif lesson.mastery == 1 then
        local fee = G.measure("cost", 0)
        A.picture(r.pictures[1], C.resource.gold, fee)
        if visit.wallet.resources[C.resource.gold] < fee then
            r.mode = "refuse"
            r.text = text.poor({skill = skill, gold = fee})
            return
        end
        local change = A.offer(r, "confirm")
        change.promote = true
        change.payment.change[C.resource.gold] = -fee
        r.text = text.advanced({skill = skill, gold = fee})
    elseif visit.human then
        A.offer(r, "confirm").forgetSkill = true
        r.text = text.forget({skill = skill})
        r.options[0].after = text.removed({skill = skill})
    else
        r.mode = "refuse"
    end
end

return table.freeze({ scan = scan, instructor = instructor, subject = subject, tutor = tutor, witch = witch })
