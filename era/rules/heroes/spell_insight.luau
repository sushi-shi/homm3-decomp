--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local text = T.mysticism

-- The daily recovery rule sets a floor based on mastery. Supplement that
-- rate with the specialist's bonus and the computer player's extra share.
local function replenish(e: E.ManaRecovery, r: E.ManaRecoveryResult)
    if (G.provider("careers") ~= nil) or e.phase ~= "ordinary" or e.mysticism < 1 or e.maximum <= 0 then return end
    local bonus = if e.specialist then G.measure("power", e.maximum, {level = e.level, high = 32767}) else 0
    r.mode = "supplement"
    r.rate = if e.human then bonus else 2 * bonus + e.maximum * e.mysticism // 20
end

local guildLevels = table.freeze({4, 5, 5, 5, 5, 5, 3, 3, 5})

local function inspect(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.device ~= "right" or not e.down then return end
    local sight = e.sight
    if e.screen == "adventure" and e.role == "enemyHero" then
        local range = sight.radius + 1
        if sight.rank < 3 or sight.dist2 >= range * range then return end
        local cost = G.measure("cost", 0, {high = 32767})
        if sight.mana < cost then return end
        r.inspect.mana = cost
        r.notice = text.inspectHero({cost = cost, hero = sight.hero, subject = sight.subject})
    elseif e.screen == "town" and e.role == "guild" then
        local limit = guildLevels[sight.town + 1]
        if not limit or sight.rank < 2 or sight.guild < 1 or sight.guild >= limit or sight.mana < 0 then return end
        r.inspect.mana = sight.mana
        r.inspect.movement = true
        r.inspect.levels = limit
        r.notice = text.inspectGuild({hero = sight.hero, town = sight.subject})
    else
        return
    end
    r.action = "inspect"
end

local function forecast(e: E.CalendarPlan, r: E.CalendarPlanResult)
    if e.phase == "seer" and e.weekday == 2 then
        r.reader = -1
        for slot = 0, #e.ranks - 1 do
            if e.ranks[slot] > 0 then
                r.reader = slot + 1
                return
            end
        end
    elseif e.phase == "sample" and e.story.requested then
        r.message = if e.story.forecast ~= ""
            then text.predictWeek({forecast = e.story.forecast, hero = e.story.hero})
            else text.revealGuild({hero = e.story.hero})
    end
end

return table.freeze({replenish = replenish, inspect = inspect, forecast = forecast})
