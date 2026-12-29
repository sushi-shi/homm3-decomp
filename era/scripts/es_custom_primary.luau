--!strict
--@option 881
-- ERA Scripts 881. Keep fractional Scholar credits in hundredths across saves.
local api = require("./api")
local say = require("./text_es881").say
local credits = { 100, 125, 150, 200 }

local function level(e: api.HeroLevel, r: api.HeroLevelResult)
    if e.phase ~= "award" or not e.human or e.setup then return end
    r.action, r.credit = "grant", credits[e.scholar + 1]
end

local function balance(e: api.HeroSheet, r: api.HeroSheetResult)
    if e.view == "level" and e.banked then
        r.primary = say("es.881.avail", {points = math.max(0, e.credit // 100)})
    end
end

local function spend(e: api.HeroCommand, r: api.HeroCommandResult)
    if e.view ~= "hero" or e.control ~= "primary" or e.owner ~= e.viewer or e.owner < 0
        or not e.down or e.right or not e.shift or e.held >= 0 then return end
    local points = math.max(0, e.credit // 100)
    local limit = math.min(points, e.room)
    if limit == 0 then
        r.action = "notice"
        r.prompt = if points == 0 then say("es.881.noPoint") else say("es.881.avail", {points = 0})
    elseif e.phase == "input" then
        r.action, r.amount, r.price = "improve", math.min(e.amount, limit), 100
    else
        r.title = say("es.881.avail", {points = limit})
        r.amount, r.price = limit, 100
        if e.phase == "start" then
            r.action, r.prompt = "confirm", say("es.881.ask1") .. "\n" .. r.title
        else
            r.action, r.prompt = "input", say("es.881.ask2")
        end
    end
end

return { onHeroLevel = api.at(430, level), onHeroCommand = api.at(200, spend), onHeroSheet = api.at(200, balance) }
