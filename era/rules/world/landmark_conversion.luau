--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local game = W.game

local artifact, campfire, pond, bank, dwelling, marletto, utopia = 5, 12, 14, 16, 17, 23, 25
local faerieRing, idol, leanTo, garden, landmark, flag, refugeeCamp, resource = 28, 38, 39, 55, 63, 64, 78, 79
local sanctuary, seaChest, crypt, shrineOne, shrineTwo, shrineThree, scroll = 80, 82, 84, 88, 89, 90, 93
local tavern, temple, thieves, learningStone, chest, factory, warSchool, windmill, witchHut, guild =
    95, 96, 97, 100, 101, 106, 107, 112, 113, 213
local any, sand, grass, snow, underground = -1, 1, 2, 3, 6
local every = -1 -- the subtype of a source that takes all objects of its kind

type Source = {object: C.Object, subtype: number, percent: C.Amount}
type Footprint = "single" | "left" | "right" | "both" | "dreams" | "academy"
-- The closed ground that a site needs.
type Wall = number
local wall = table.freeze({none = 0, behind = 1, beside = 2})
type Site = {feature: string, object: C.Object, subtype: number, footprint: Footprint, terrain: C.Terrain, wall: Wall}
type Pass = {sources: {Source}, sites: {Site}, afterGeneration: boolean?}

local function from(object: C.Object, subtype: number, percent: C.Amount): Source
    return {object = object, subtype = subtype, percent = percent}
end

-- The entrance E stays in place when replacing single (E), left (#E),
-- right (E#) and both (#E#) sites. A Utopia has two special footprints.
-- A wall behind asks for closed ground (#) behind the entrance, as wide as
-- the footprint. The Junk Merchant needs J beside it instead.
--
--   single     left      right      both
--     #        # #        # #      # # #
--     E          E        E          E      J . E
local function site(feature: string, object: C.Object, subtype: number, footprint: Footprint,
                    terrain: C.Terrain, wall: Wall): Site
    return {
        feature = feature, object = object, subtype = subtype, footprint = footprint,
        terrain = terrain, wall = wall,
    }
end

local passes: {Pass} = {
    {
        sources = {
            from(shrineOne, every, 60), from(learningStone, every, 20), from(witchHut, every, 15),
            from(windmill, every, 10)
        },
        sites = {
            site("arcane_tower", landmark, 9, "single", any, 0),
            site("magic_mushrooms", landmark, 14, "single", any, 0),
            site("magic_mushrooms", landmark, 18, "single", any, 0),
            site("magic_mushrooms", landmark, 23, "single", any, 1),
            site("magic_mushrooms", landmark, 29, "single", any, 0),
            site("living_skull", landmark, 50, "single", any, 1),
            site("potion_fountains", landmark, 48, "single", any, 0),
            site("alms_house", landmark, 24, "single", snow, 0),
            site("death_chamber", landmark, 15, "single", any, 0),
        },
    },
    {
        sources = {from(bank, 1, 80), from(garden, 0, 80), from(crypt, 0, 80)},
        sites = {
            site("wild_dwellings", dwelling, 91, "both", any, 0),
            site("wild_dwellings", dwelling, 99, "left", any, 1),
            site("wild_banks", bank, 20, "both", any, 1),
            site("junk_merchant", landmark, 8, "both", any, 2),
            site("potion_fountains", landmark, 2, "both", any, 1),
            site("mysterious_dwelling", landmark, 3, "both", any, 0),
            site("adventure_cave", landmark, 57, "both", any, 0),
            site("artificer", landmark, 52, "both", any, 0),
            site("freelancers", guild, 0, "both", any, 0),
        },
    },
    {
        sources = {from(bank, 3, 70), from(bank, 2, 70), from(flag, every, 75), from(marletto, every, 25)},
        sites = {
            site("wild_banks", bank, 11, "left", any, 1),
            site("school_of_wizardry", landmark, 62, "left", any, 0),
            site("emerald_tower", landmark, 65, "left", any, 0),
            site("wild_dwellings", dwelling, 94, "left", any, 0),
            site("wild_dwellings", dwelling, 96, "left", any, 0),
            site("wild_dwellings", dwelling, 98, "left", any, 0),
            site("commander_sanctuary", sanctuary, 0, "left", any, 0),
        },
    },
    {
        sources = {from(bank, 3, 40), from(bank, 2, 40), from(flag, every, 50), from(marletto, every, 10)},
        sites = {
            site("elite_dwellings", dwelling, 80, "left", any, 0),
            site("elite_dwellings", dwelling, 82, "left", any, 1),
            site("elite_dwellings", dwelling, 83, "left", any, 0),
            site("elite_dwellings", dwelling, 85, "left", any, 0),
            site("elite_dwellings", dwelling, 86, "left", any, 0),
            site("elite_dwellings", dwelling, 88, "left", any, 0),
        },
    },
    {
        sources = {
            from(bank, 4, 70), from(bank, 0, 70), from(bank, 5, 70), from(temple, every, 75),
            from(factory, every, 75), from(faerieRing, every, 75), from(pond, every, 80),
        },
        sites = {
            site("wild_dwellings", dwelling, 89, "right", underground, 0),
            site("wild_dwellings", dwelling, 90, "right", snow, 0),
            site("wild_dwellings", dwelling, 92, "right", any, 0),
            site("wild_dwellings", dwelling, 93, "right", any, 0),
            site("wild_dwellings", dwelling, 95, "right", snow, 1),
            site("wild_dwellings", dwelling, 97, "right", any, 0),
            site("wild_dwellings", dwelling, 100, "right", any, 0),
            site("wild_banks", bank, 12, "right", snow, 1),
            site("wild_banks", bank, 17, "right", any, 0),
            site("wild_banks", bank, 18, "right", any, 0),
            site("sphinxes", landmark, 10, "right", sand, 0),
            site("sphinxes", landmark, 13, "right", snow, 0),
            site("sphinxes", landmark, 12, "right", grass, 0),
            site("transformation_altar", landmark, 20, "right", any, 0),
            site("tavern_gambling", tavern, 0, "right", any, 0),
        },
    },
    {
        sources = {
            from(bank, 4, 25), from(bank, 0, 25), from(bank, 5, 25),
            from(faerieRing, every, 40), from(pond, every, 60)
        },
        sites = {
            site("elite_dwellings", dwelling, 81, "right", any, 0),
            site("elite_dwellings", dwelling, 84, "right", any, 0),
            site("elite_dwellings", dwelling, 87, "right", any, 0),
        },
    },
    {
        sources = {from(leanTo, every, 10)},
        sites = {site("elite_dwellings", dwelling, 62, "left", snow, 0)},
    },
    {
        sources = {from(refugeeCamp, every, 10), from(thieves, every, 30)},
        sites = {site("elite_dwellings", dwelling, 63, "left", any, 0)},
    },
    {
        sources = {from(seaChest, every, 20)},
        sites = {site("wild_banks", bank, 19, "single", any, 0)},
    },
    {
        sources = {from(utopia, every, 40)},
        sites = {
            site("palace_of_dreams", landmark, 33, "dreams", any, 0),
            site("battle_academy", landmark, 32, "academy", any, 0),
        },
    },
    {
        sources = {from(warSchool, every, 60)},
        sites = {
            site("summoning_stones", landmark, 21, "both", any, 1),
            site("mirror", landmark, 66, "left", any, 1),
        },
    },
    {
        afterGeneration = true,
        sources = {from(chest, 0, 50)},
        sites = {
            site("trapped_chests", chest, 1, "single", any, 0),
            site("deed_chests", chest, 5, "single", any, 0),
        },
    },
    {
        afterGeneration = true,
        sources = {from(scroll, every, 10)},
        sites = {site("spellbook", artifact, 0, "single", any, 0)},
    },
    {
        afterGeneration = true,
        sources = {from(bank, 6, 80)},
        sites = {
            site("thin_hives", windmill, 0, "single", any, 0),
            site("thin_hives", witchHut, 0, "single", any, 0),
            site("thin_hives", campfire, 0, "single", any, 0),
        },
    },
    {
        afterGeneration = true,
        sources = {
            from(resource, 1, 10), from(resource, 3, 10), from(resource, 4, 10),
            from(resource, 5, 10), from(scroll, every, 20)
        },
        sites = {
            site("power_stones", chest, 7, "single", any, 0),
            site("power_stones", chest, 8, "single", any, 0),
            site("power_stones", chest, 9, "single", any, 0),
            site("power_stones", chest, 10, "single", any, 0),
        },
    },
    {
        sources = {from(shrineTwo, every, 40), from(shrineThree, every, 40), from(idol, every, 50)},
        sites = {site("forgotten_shrine", landmark, 22, "single", any, 0)},
    },
}

local densities = {"wogify_light", "wogify_dense", "wogify"}
local function density(): string?
    for _, name in ipairs(densities) do
        if G.enabled(name) then return name end
    end
    return nil
end

-- Ground beyond the edge counts as closed, water never does.
local function closed(object: W.Object, dx: number, dy: number): boolean
    local square = game:square(object.x + dx, object.y + dy, object.z)
    return not square or (square.blocked and not square.water)
end

local function sailable(x: number, y: number, z: number): boolean
    local square = game:square(x, y, z)
    return square ~= nil and square.water and not square.blocked
end

-- A ship can take a Sea Chest E from any side, but a Lost Bottle only from
-- the sides and below. If water above E leads to the chest, one side must
-- be open, and that side must connect to the row above.
--
--     1 2 3
--     L E R
local function bottleFits(chest: W.Object): boolean
    local x, y, z = chest.x, chest.y, chest.z
    local ground = game:square(x, y, z)
    if not ground or not ground.water then return false end
    if y == 0 then return true end
    local left, middle, right = sailable(x - 1, y - 1, z), sailable(x, y - 1, z), sailable(x + 1, y - 1, z)
    if not left and not middle and not right then return true end
    return (sailable(x - 1, y, z) and (middle or left)) or (sailable(x + 1, y, z) and (middle or right))
end

local function suits(old: W.Object, source: C.Object, dest: Site): boolean
    local ground = old.square
    if not ground or dest.terrain >= 0 and dest.terrain ~= ground.terrain then return false end
    if source == utopia and ground.water then return false end
    if source == seaChest and not bottleFits(old) then return false end
    if dest.wall == 2 then return closed(old, -2, 0) end
    if dest.wall == 0 then return true end
    local left = dest.footprint == "left" or dest.footprint == "both"
    local right = dest.footprint == "right" or dest.footprint == "both"
    return closed(old, 0, -1) and (not left or closed(old, -1, -1)) and (not right or closed(old, 1, -1))
end

-- Logs and stumps on the ground of a Dragon Utopia that its replacement
-- leaves open. E is the entrance.
--
--     dreams             academy
--     . . + . + +        . . + . + +
--     + + . . . .        + . . . . .
--     . . . . E .        . . + . E .
local gaps: {[string]: {{C.Amount}}} = {
    dreams = {{-4, -1}, {-3, -1}, {-2, -2}, {0, -2}, {1, -2}},
    academy = {{-4, -1}, {-2, 0}, {-2, -2}, {0, -2}, {1, -2}},
}

local function coveredGaps(old: W.Object, footprint: Footprint): {W.Square}
    local covered: {W.Square} = {}
    for _, at in ipairs(gaps[footprint] or {}) do
        local square = game:square(old.x + at[1], old.y + at[2], old.z)
        if square and square.blocked and not square.entrance then table.insert(covered, square) end
    end
    return covered
end

local stump, log = C.object.terrainStump, C.object.terrainLog
local function fill(square: W.Square)
    if square.blocked or square.entrance then return end
    local above = square.object
    if above and (above.kind == C.object.event or above.kind == C.object.hero or above.kind == C.object.boat) then return end
    square:place(if G.roll(0, 1) == 1 then stump else log, 0)
end

-- What the replacement holds.
local function furnish(new: W.Object, lessons: {C.Skill})
    if new.kind == windmill or new.kind == campfire then
        new.resource = G.roll(C.resource.wood, C.resource.gems)
        new.amount = if new.kind == windmill then 3 + G.roll(0, 3) else 6
    elseif new.kind == witchHut then
        new.lesson = lessons[1 + G.roll(0, #lessons - 1)]
    end
end

-- An authored pickup, a chest of artifacts or a large purse stays.
local function replaceable(old: W.Object): boolean
    if old.goal and old.kind == resource or old.custom then return false end
    if old.kind == chest then return old.artifact < 0 and old.amount <= 2000 end
    return old.kind ~= seaChest or old.artifact < 0
end

local dwellingsWin = 8 -- the victory condition of flagging every dwelling
local function replaceSource(old: W.Object, chance: C.Amount, sites: {Site}, lessons: {C.Skill})
    if not replaceable(old) or G.roll(0, 99) >= chance then return end
    -- Draw from the legal candidates. A single missing picture or a different
    -- wall does not prevent other conversions on this square.
    local choices: {Site} = {}
    for _, dest in ipairs(sites) do
        if dest.object == dwelling and game.victory == dwellingsWin then continue end
        if suits(old, old.kind, dest) and old:fits(dest.object, dest.subtype) then table.insert(choices, dest) end
    end
    while #choices > 0 do
        local pick = 1 + G.roll(0, #choices - 1)
        local dest = choices[pick]
        choices[pick] = choices[#choices]
        table.remove(choices)
        if dest.object == witchHut and #lessons == 0 then continue end
        local covered = coveredGaps(old, dest.footprint)
        if old:replace(dest.object, dest.subtype) then
            furnish(old, lessons)
            for _, square in ipairs(covered) do fill(square) end
            return
        end
    end
end

local function applies(dest: Site, dense: string?, commanders: boolean): boolean
    if not G.enabled(dest.feature) or (not dense and dest.feature ~= "thin_hives") then return false end
    local stones = dest.object == sanctuary or (dest.object == chest and dest.subtype >= 7)
    return commanders or not stones
end

local function run(first: number, last: number)
    local dense = density()
    local commanders = G.provider("commanders") ~= nil and game:creature(C.creature.paladinA) ~= nil
    -- The generator of random maps has already placed the extra sites.
    local placed = game.generated and G.enabled("world_generation")
    local lessons: {C.Skill} = {}
    for id = 0, 27 do
        local skill = game:skill(id)
        if skill and not skill.banned and id ~= C.skill.necromancy then table.insert(lessons, id) end
    end
    for step = first, last do
        local pass = passes[step]
        if placed and not pass.afterGeneration then continue end
        local sites: {Site} = {}
        for _, dest in ipairs(pass.sites) do
            if applies(dest, dense, commanders) then table.insert(sites, dest) end
        end
        if #sites == 0 then continue end
        for _, source in ipairs(pass.sources) do
            local chance = 100 * source.percent
            if source.object == bank and source.subtype == 6 then
                chance = G.measure("chance", chance, {of = "thin_hives"})
            end
            if dense then chance = G.measure("chance", chance, {of = dense}) end
            -- From the last square to the first. One object of each kind stays,
            -- and so does one under a hero.
            local found: {W.Object} = {}
            for _, object in ipairs(game:objects(source.object)) do
                if object.kind == source.object and (source.subtype < 0 or object.subtype == source.subtype) then
                    table.insert(found, object)
                end
            end
            for i = #found, 2, -1 do replaceSource(found[i], chance // 100, sites, lessons) end
        end
    end
end

-- The game stocks the new chests between the two parts.
local chestPass = 12
local function sites(_: E.MapPrepared, _: E.MapPreparedResult) run(1, chestPass) end
local function remains(_: E.MapPrepared, _: E.MapPreparedResult) run(chestPass + 1, #passes) end

return table.freeze({sites = sites, remains = remains})
