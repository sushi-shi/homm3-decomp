--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local State = require("../api/state")
local W = require("../api/world")

-- Scholar can add fractions of a primary point. Only whole points may be spent.
-- The hundredths wait with the hero, also on the way to the next campaign map.
local point = 100
local banked = State.career("custom_primary.points")

local function credits(rank: number): number
    return G.measure("reward", point, {of = "custom_primary", rank = math.clamp(rank, 0, 3), low = 1, high = 1000})
end

local function points(amount: number): string
    local whole = math.modf(amount / point)
    local fraction = amount - whole * point
    local pad = if fraction >= 0 and fraction < 10 then "0" else ""
    return tostring(whole) .. "." .. pad .. tostring(fraction)
end

local function bank(e: E.HeroLevel, r: E.HeroLevelResult)
    if e.phase ~= "award" or not e.human or e.setup or e.third or e.banked or G.enabled("third_class") then return end
    local hero = assert(W.game:hero(e.hero))
    banked:set(hero, banked:get(hero) + credits(e.scholar))
    r.action = "grant"
    r.banked = true
end

local function showBalance(e: E.HeroSheet, r: E.HeroSheetResult)
    local hero = W.game:hero(e.id)
    if e.view == "level" and e.banked and hero and not G.enabled("third_class") then
        r.primary = T.custom_primary.spendHint({points = points(banked:get(hero))})
    end
end

local function spend(e: E.Clicked, r: E.ClickedResult)
    local hero, ui, text = e.hero, W.ui, T.custom_primary
    if not hero or not hero.owner or hero.owner ~= e.player or ui.held >= 0 or G.enabled("third_class") then return end
    r.handled = true
    local credit, room = banked:get(hero), hero:primaryRoom(e.slot)
    local limit = math.min(credit // point, room)
    local balance = {points = points(credit)}
    local picture = {C.picture.attack + e.slot, math.max(0, limit)}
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

local function necromancy(e: E.HeroCommand, r: E.HeroCommandResult)
    if (e.view ~= "hero" and e.view ~= "meeting") or e.control ~= "skill" or e.part ~= "icon"
        or e.skill ~= C.skill.necromancy or e.mastery == 0 or e.held >= 0 or not e.ctrl or not e.down
        or e.right or e.owner < 0 or e.owner ~= e.viewer then return end
    if e.phase == "start" then
        local text = T.disable_necromancy
        r.action = "confirm"
        r.prompt = if e.disabled then text.resume() else text.stop()
    elseif e.phase == "accept" then
        r.action = "preference"
    else
        return
    end
    r.disable = not e.disabled
end

local function disabledLabel(e: E.HeroSheet, r: E.HeroSheetResult)
    if not e.raisingDisabled or e.owner ~= e.viewer or not r.layout then return end
    if e.view ~= "hero" and e.view ~= "preview" and e.view ~= "meeting" and e.view ~= "overview" then return end
    for i = 0, e.places - 1 do
        if r.slots[i].skill == C.skill.necromancy then
            r.slots[i].label = T.disable_necromancy.disabled()
        end
    end
end

return table.freeze({
    credits = credits, points = points, bank = bank, showBalance = showBalance, spend = spend,
    necromancy = necromancy, disabledLabel = disabledLabel,
})
