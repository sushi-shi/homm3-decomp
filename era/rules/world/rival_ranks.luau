--!strict
-- How the computer orders its heroes, the strongest first. The most useful
-- artifacts, troops and lessons go to the first ones.
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local Tyranny = require("../economy/tyranny")

local skill, unit, spell, kinds = C.skill, C.creature, C.spell, C.specialty

local Ranks = {}

-- What the specialty of a hero is worth, 100 for an ordinary one.
function Ranks.specialty(hero: W.Hero): number
    local kind, subject = hero.specialty, hero.specialtySubject
    if kind == kinds.secondarySkill then
        if subject == skill.navigation or subject == skill.mysticism or subject == skill.eagleEye
            or subject == skill.estates or subject == skill.artillery or subject == skill.intelligence then
            return 30
        elseif subject == skill.logistics or subject == skill.armorer or subject == skill.offense
            or subject == skill.resistance or subject == skill.necromancy then
            return 120
        end
    elseif kind == kinds.creature or kind == kinds.creatureUniversal then
        if subject == unit.ballista or subject == unit.troglodyte or subject == unit.imp
            or subject == unit.gnoll or subject == unit.dwarf or subject == unit.walkingDead
            or subject == unit.goblin then
            return if kind == kinds.creature then 35 else 65
        elseif subject == unit.demon or subject == unit.skeleton then
            return if kind == kinds.creature then 120 else 150
        end
        if kind == kinds.creatureUniversal and G.enabled("specialization") then return 115 end
    elseif kind == kinds.resource then
        return 25
    elseif kind == kinds.spell then
        if not G.enabled("remagic") and (subject == spell.chainLightning or subject == spell.haste
            or subject == spell.meteorShower or subject == spell.stoneSkin) then return 35 end
        return 65
    elseif kind == kinds.speed and subject == 2 :: C.Amount then
        return 150
    elseif kind == kinds.wog and subject == C.subject.darkness then
        return 35
    end
    return 100
end

-- Level and skills count, without what artifacts add, so that heroes in a
-- tavern compare with those on the map.
function Ranks.score(hero: W.Hero): number
    local attack, defense = hero:base(C.primary.attack), hero:base(C.primary.defense)
    local power, knowledge = hero:base(C.primary.power), hero:base(C.primary.knowledge)
    return math.clamp(hero.level * 6 * Ranks.specialty(hero) + (attack + defense) * 150 + (power + knowledge) * 100
        - math.max(0, knowledge - 18) * 50, 0, 2147483647)
end

-- Up to 20 heroes. The Tyrant plans for nobody.
function Ranks.list(player: W.Player): {W.Hero}
    if player.human or not player.alive or Tyranny.leads(player.color) then return {} end
    local scores: {[number]: number} = {}
    local heroes: {W.Hero} = {}
    for _, hero in ipairs(player.allHeroes) do
        scores[hero.id] = Ranks.score(hero)
        table.insert(heroes, hero)
    end
    table.sort(heroes, function(a: W.Hero, b: W.Hero): boolean
        local first, second = scores[a.id], scores[b.id]
        return if first ~= second then first > second else a.id < b.id
    end)
    while #heroes > 20 do table.remove(heroes) end
    return heroes
end

-- The hero's place in that list from 1, or none.
function Ranks.position(hero: W.Hero): C.Row
    local owner = hero.owner
    if not owner then return 0 end
    for i, other in ipairs(Ranks.list(owner)) do
        if other.id == hero.id then return i end
    end
    return 0
end

return table.freeze(Ranks)
