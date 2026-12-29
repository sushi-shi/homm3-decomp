--!strict
--@option 783
-- ERA Scripts 783. Only human visits pay. AI keeps the game's fallback.
local api = require("./api")
local scan = require("./site_scan")
local ids = require("./ids")
local skill = ids.skill
local say = require("./text_es783").say

local function convert(e: api.MapSite, r: api.MapSiteResult)
    local roll = api.draw(0, 31)
    r.action = "scholar"
    r.lesson = if e.land and roll == 4 + skill.navigation then 4 + skill.logistics else roll
end

local function picture(icon: api.Picture, lesson: api.SiteLesson, popup: boolean)
    if lesson.kind == "primary" then
        icon.kind, icon.id = 31+lesson.topic, 1
    elseif lesson.kind == "secondary" then
        -- A known location shows the Expert icon. A lesson shows the rank to gain.
        icon.kind, icon.id = 20, lesson.topic*3+3+(if popup then 2 else lesson.mastery)
    else
        icon.kind, icon.id = 9, lesson.topic
    end
end

local function query(e: api.AdventureQuery, r: api.AdventureQueryResult)
    local offer = e.offer
    if offer.visit.object ~= ids.object.scholar or e.purpose ~= "popup" or not offer.used then return end
    if offer.lesson.kind == "none" then return end
    r.handled, r.hint = true, say("es.783.rmb")
    picture(r.picture, offer.lesson, true)
end

local function teach(e: api.AdventureUse, r: api.AdventureUseResult)
    local offer = e.offer
    local lesson, spell = offer.lesson, offer.spells[0]
    if offer.visit.object ~= ids.object.scholar or lesson.kind == "none" then return end
    if lesson.blocked then r.mode = "refuse"; return end
    if not lesson.human then return end

    -- The visitor has seen the subject even when refusing the price.
    r.see = true
    local price = 250
    local problem = ""
    if lesson.kind == "secondary" then
        if lesson.mastery == 3 then r.mode = "normal"; return end
        price = 500 * (lesson.mastery + 1)
        if lesson.mastery == 0 and lesson.full then problem = "es.783.noNew" end
    elseif lesson.kind == "spell" then
        price = spell.level * spell.level * 200
        if not offer.book then problem = "es.783.spell0" end
        if offer.wisdom < spell.level - 2 then problem = "es.783.spell" .. (spell.level - 2) end
        if spell.known then problem = "es.783.noNew" end
    elseif lesson.full then
        problem = "es.783.noNew"
    end
    price = price * (100 - lesson.discount) // 100
    if problem == "" and offer.visit.wallet.resources[6] < price then problem = "es.783.cantAfford" end
    local condition = say(if problem == "" then "es.783.ask" else problem, {gold=price})
    r.text = say("es.783.dlg", {spec=lesson.name, condition=condition})
    picture(r.pictures[0], lesson, false)
    if lesson.kind ~= "spell" or not spell.known then
        r.pictures[1].kind, r.pictures[1].id = 6, -100000-price
    end
    if problem ~= "" then r.mode = "refuse"; return end
    local option = r.options[0]
    r.mode, r.pick, option.id = "confirm", 1, 1
    option.change.mark = "lesson"
    option.change.payment.change[6] = -price
    if lesson.kind == "primary" then option.change.primary[lesson.topic] = 1
    elseif lesson.kind == "secondary" then option.change.promote = true
    else option.change.teach = "first" end
end

return {
    onMapScan = scan.only("convert", {ids.object.obelisk}),
    onMapSite = convert,
    onAdventureUse = teach,
    onAdventureQuery = query,
}
