--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("../api/numbers")
local State = require("../api/state")
local W = require("../api/world")

-- Scholar can add fractions of a primary point. Only whole points may be spent.
-- The hundredths wait with the hero, also on the way to the next campaign map.
local point = 100
local banked = State.career("custom_primary.points")

local function credits(rank: C.Mastery): number
    return G.measure("reward", point, {of = "custom_primary", rank = math.clamp(rank, 0, 3), low = 1, high = 1000})
end

local function points(amount: number): string
    local whole = math.modf(amount / point)
    local fraction = amount - whole * point
    local pad = if fraction >= 0 and fraction < 10 then "0" else ""
    return tostring(whole) .. "." .. pad .. tostring(fraction)
end

-- The point of a level goes to the bank, and Scholar can make it more.
local function bank(e: E.LevelOffered, r: E.LevelOfferedResult)
    local hero = e.hero
    if e.setup or r.handled or r.primary < 0 or not hero.owner or not hero.owner.human or G.enabled("third_class") then return end
    banked:set(hero, banked:get(hero) + credits(hero:skill(C.skill.magicScholar)))
    r.primary = C.primary.none
    r.words = T.custom_primary.spendHint({points = points(banked:get(hero))})
end

local function spend(e: E.Clicked, r: E.ClickedResult)
    local hero, ui, text = e.hero, W.ui, T.custom_primary
    if not hero or not hero.owner or hero.owner ~= e.player or ui.held >= 0 or G.enabled("third_class") then return end
    r.handled = true
    local credit, room = banked:get(hero), hero:primaryRoom(e.slot)
    local limit = math.min(credit // point, room)
    local balance = {points = points(credit)}
    local picture = {N.statPicture(e.slot), math.max(0, limit)}
    if limit <= 0 then
        ui:message(if room == 0 then text.limitReached() else text.insufficient(balance), picture)
        return
    end
    if not ui:ask(text.improve(balance), picture) then return end
    local amount = ui:amount(text.balance(balance), text.chooseAmount({limit = limit}), 1, limit)
    if not amount then return end
    banked:set(hero, credit - amount * point)
    hero:improve(e.slot, amount)
    ui:refresh()
end

-- A hero who raises nobody.
local resting = State.hero("disable_necromancy.resting")
local function necromancy(e: E.Clicked, r: E.ClickedResult)
    local hero, text = e.hero, T.disable_necromancy
    if not hero or not hero.owner or not hero.owner.present or e.slot ~= C.skill.necromancy or W.ui.held >= 0 then return end
    r.handled = true
    local off = resting:on(hero)
    if W.ui:ask(if off then text.resume() else text.stop(), {C.picture.secondarySkill, N.skillPicture(C.skill.necromancy, C.mastery.expert)}) then
        resting:mark(hero, not off)
        W.ui:refresh()
    end
end

local function raising(e: E.HeroNumber, r: E.HeroNumberResult)
    if resting:on(assert(e.hero)) then r.value = 0 end
end

local function disabledLabel(e: E.HeroText, r: E.HeroTextResult)
    if e.id == C.skill.necromancy and resting:on(e.hero) and e.hero.owner and e.hero.owner.present then
        r.title = T.disable_necromancy.disabled()
    end
end

return table.freeze({
    credits = credits, points = points, bank = bank, spend = spend,
    necromancy = necromancy, raising = raising, disabledLabel = disabledLabel,
})
