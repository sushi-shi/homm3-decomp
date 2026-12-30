--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local Weeks = require("../economy/week_forecasts")
local text = T.mysticism

-- The daily recovery rule sets a floor based on mastery. Supplement that
-- rate with the specialist's bonus and the computer player's extra share.
local function replenish(e: E.HeroNumber, r: E.HeroNumberResult)
    if G.enabled("advanced_classes") then return end
    local hero = assert(e.hero)
    local rank, limit = hero:skill(C.skill.mysticism), hero.maxMana
    if rank < C.mastery.basic or limit <= 0 then return end
    local specialist = hero.specialty == C.specialty.secondarySkill and hero.specialtySubject == C.skill.mysticism
    local bonus = if specialist then G.measure("power", limit, {level = hero.level, high = 32767}) else 0
    local owner = hero.owner
    r.value += if owner and owner.human then bonus else 2 * bonus + limit * rank // 20
end

local mysticism = C.skill.mysticism
local guildLevels: {C.Amount} = table.freeze({4, 5, 5, 5, 5, 5, 3, 3, 5})
local tower = C.faction.tower

local function skillPicture(rank: C.Mastery): number
    return 3 * mysticism + 2 + rank
end

-- An Expert looks at an enemy hero nearby. Whoever declines sees what the
-- game shows of him.
local function inspectHero(e: E.Clicked, r: E.ClickedResult)
    local hero, player, ui = e.hero, e.player, W.ui
    local rival = if e.object then e.object.hero else nil
    local enemy = if rival then rival.owner else nil
    if not hero or not player or hero.owner ~= player or not rival or not enemy or player:allied(enemy) then return end
    local rank, cost = hero:skill(mysticism), G.measure("cost", 0, {high = 32767})
    local reach, x, y = hero.sight + 1, hero.x - rival.x, hero.y - rival.y
    if rank < C.mastery.expert or hero.z ~= rival.z or x * x + y * y >= reach * reach or hero.mana < cost then return end
    if not ui:ask(text.inspectHero({cost = cost, hero = hero.name, subject = rival.name}),
        {C.picture.secondarySkill, skillPicture(rank), C.picture.mana, -cost}) then return end
    hero.mana -= cost
    r.handled = true
    rival:open("screen")
end

-- An Advanced Mystic gives all mana and movement to see the floors of the
-- own guild that are still to come.
local function inspectGuild(e: E.Clicked, r: E.ClickedResult)
    local town, player, ui = e.town, e.player, W.ui
    if not town or town.owner ~= player or e.slot :: C.Building > C.building.mageGuild5 then return end
    local hero = town.visitor or town.garrison
    if not hero or hero.owner ~= player then return end
    local built: C.Amount = 0
    while built < 5 and town:has(built) do built += 1 end
    local rank, limit = hero:skill(mysticism), guildLevels[town.faction + 1]
    if not limit or rank < C.mastery.advanced or built < 1 or built >= limit then return end
    -- The workshop of a class or the question to tear the guild down comes next.
    r.handled = not G.enabled("demolition") and not G.enabled("advanced_classes")
    if not ui:ask(text.inspectGuild({hero = hero.name, town = town.name}),
        {C.picture.secondarySkill, skillPicture(rank), C.picture.buildingTt0 + town.faction, limit - 1,
            C.picture.mana, -hero.mana}) then return end
    hero.mana = 0
    hero.movement = 0
    local pictures: {number} = {}
    local answer = text.revealGuild({hero = hero.name})
    for level = 1, limit do
        for place = 1, 6 - level + (if town.faction == tower then 1 else 0) do
            local id = town:scroll(level, place)
            if id < C.spell.first or town:withheld(level, place) then continue end
            if #pictures == 16 then
                ui:message(answer, pictures)
                pictures = {}
            end
            table.insert(pictures, C.picture.spell)
            table.insert(pictures, id)
        end
    end
    ui:message(answer, pictures)
end

-- On the second day of a week the first hero with Mysticism tells what the
-- next one brings.
local function forecast(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player or not player.human or W.game.weekday ~= C.weekday.tuesday or not G.provider("calendar") then
        return
    end
    for _, hero in ipairs(player.heroes) do
        local rank = hero:skill(C.skill.mysticism)
        if rank > C.mastery.none then
            local week, picture = Weeks.foresee(player, hero)
            if week then
                W.ui:message(text.predictWeek({forecast = week, hero = hero.name}),
                    {C.picture.secondarySkill, skillPicture(rank), picture[1], picture[2]})
            end
            return
        end
    end
end

return table.freeze({
    replenish = replenish, inspectHero = inspectHero, inspectGuild = inspectGuild, forecast = forecast,
})
