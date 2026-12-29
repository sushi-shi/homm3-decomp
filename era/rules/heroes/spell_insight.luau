--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local Weeks = require("../economy/week_forecasts")
local specialty = require("./hero_armies").specialty
local text = T.mysticism

-- The daily recovery rule sets a floor based on mastery. Supplement that
-- rate with the specialist's bonus and the computer player's extra share.
local function replenish(e: E.HeroNumber, r: E.HeroNumberResult)
    if G.enabled("advanced_classes") then return end
    local hero = assert(e.hero)
    local rank, limit = hero:skill(C.skill.mysticism), hero.maxMana
    if rank < 1 or limit <= 0 then return end
    local specialist = hero.specialty == specialty.secondary and hero.specialtySubject == C.skill.mysticism
    local bonus = if specialist then G.measure("power", limit, {level = hero.level, high = 32767}) else 0
    local owner = hero.owner
    r.value += if owner and owner.human then bonus else 2 * bonus + limit * rank // 20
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
        r.inspect.answer = text.revealGuild({hero = sight.hero})
    else
        return
    end
    r.action = "inspect"
end

-- On the second day of a week the first hero with Mysticism tells what the
-- next one brings.
local function forecast(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player or not player.human or W.game.weekday ~= 2 or not G.provider("calendar") then return end
    for _, hero in ipairs(player.heroes) do
        local rank = hero:skill(C.skill.mysticism)
        if rank > 0 then
            local week, picture = Weeks.foresee(player, hero)
            if week then
                W.ui:message(text.predictWeek({forecast = week, hero = hero.name}),
                    {20, 3 * C.skill.mysticism + 2 + rank, picture[1], picture[2]})
            end
            return
        end
    end
end

return table.freeze({replenish = replenish, inspect = inspect, forecast = forecast})
