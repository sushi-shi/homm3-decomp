--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")

-- Scholar can add fractions of a primary point. Only whole points may be spent.
local point = 100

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
    r.action = "grant"
    r.credit = credits(e.scholar)
end

local function showBalance(e: E.HeroSheet, r: E.HeroSheetResult)
    if e.view == "level" and e.banked and not G.enabled("third_class") then
        r.primary = T.custom_primary.spendHint({points = points(e.credit)})
    end
end

local function spend(e: E.HeroCommand, r: E.HeroCommandResult)
    if e.view ~= "hero" or e.control ~= "primary" or not e.down or e.right or not e.shift
        or e.held >= 0 or e.owner < 0 or e.owner ~= e.viewer or G.enabled("third_class") then return end
    local text = T.custom_primary
    local limit = math.min(e.credit // point, e.room)
    local balance = {points = points(e.credit)}
    if limit <= 0 then
        r.action = "notice"
        r.prompt = if e.room == 0 then text.limitReached() else text.insufficient(balance)
        return
    end
    r.price = point
    r.amount = limit
    if e.phase == "start" then
        r.action = "confirm"
        r.prompt = text.improve(balance)
    elseif e.phase == "accept" then
        r.action = "input"
        r.title = text.balance(balance)
        r.prompt = text.chooseAmount({limit = limit})
    else
        r.action = "improve"
        r.amount = math.min(limit, e.amount)
    end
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
