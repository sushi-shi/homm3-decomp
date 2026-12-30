--!strict
-- What heroes learn beyond the numbers of the game: at a Learning Stone, in a
-- cursed armor and in the evening of a day without marches.
local C = require("../api/catalog")
local E = require("../api/events")
local W = require("../api/world")
local Growth = require("./primary_growth")
local building, faction, skill = C.building, C.faction, C.skill
local game = W.game

-- A Learning Stone teaches a veteran more, before the skill Learning.
local function stone(e: E.ObjectNumber, r: E.ObjectNumberResult)
    local hero = e.hero
    if hero and hero.owner and hero.level > 1 then r.value += 100 * (hero.level - 1) end
end

-- The Armor of the Damned gives a point of everything with each fifth level.
local function armor(e: E.LevelSettled, _: E.LevelSettledResult)
    local hero = e.hero
    if e.level % 5 ~= 0 or hero.guest or not hero.owner or hero:equipped(C.item.armorOfTheDamned) == 0 then return end
    for stat = C.primary.attack, C.primary.knowledge do Growth.raise(hero, stat, 1) end
end

-- The guild floors of the town where the hero is, and its Library, its Academy
-- of Battle Scholars or its Magic University.
local schools: {[C.Faction]: C.Building} = {
    [faction.tower] = building.extra1, [faction.dungeon] = building.extra2, [faction.conflux] = building.extra0,
}
local function schoolsAt(hero: W.Hero, towns: {W.Town}): number
    local x, y, z = hero.x, hero.y, hero.z
    for _, town in ipairs(towns) do
        if town.garrison ~= hero and town.visitor ~= hero and not (town.x == x and town.y == y and town.z == z) then
            continue
        end
        local count = 0
        while count < 5 and town:has(building.mageGuild1 + count) do count += 1 end
        local school = schools[town.faction]
        return if school and town:has(school) then count + 1 else count
    end
    return 0
end

-- In the evening every hundred points of movement that are left become a lesson.
local function evening(e: E.TurnEnded, _: E.TurnEndedResult)
    local player = e.player
    if not player or #game.players < 2 then return end
    for _, hero in ipairs(player.allHeroes) do
        local blocks = hero.movement // 100
        if blocks <= 0 or hero.experienceRoom <= 0 then continue end
        local rank, count = hero:skill(skill.learning), schoolsAt(hero, player.towns)
        local lesson = math.min(2147483647 - hero.experience, blocks * (10 * rank + count * (5 + rank)))
        if lesson <= 0 then continue end
        hero.movement -= blocks * 100
        hero:addExperience(lesson)
    end
end

return table.freeze({stone = stone, armor = armor, evening = evening})
