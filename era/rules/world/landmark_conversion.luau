--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local Commanders = require("../heroes/commanders")
local game = W.game

local O, bank, dwelling, landmark, terrain = C.object, C.bank, C.dwelling, C.landmark, C.terrain
-- The kinds of most sites, and the ground of those that may stand anywhere.
local creatureBank, creatureGenerator1, pyramid, treasureChest = O.creatureBank, O.creatureGenerator1, O.pyramid,
    O.treasureChest
local any = terrain.none
local every = C.subtype.any -- the subtype of a source that takes all objects of its kind

type Source = {object: C.Object, subtype: C.Subtype, percent: C.Amount}
type Footprint = "single" | "left" | "right" | "both" | "dreams" | "academy"
-- The closed ground that a site needs.
type Wall = number
local wall = table.freeze({none = 0, behind = 1, beside = 2})
type Site = {feature: string, object: C.Object, subtype: C.Subtype, footprint: Footprint, terrain: C.Terrain, wall: Wall}
type Pass = {sources: {Source}, sites: {Site}, afterGeneration: boolean?}

local function from(object: C.Object, subtype: C.Subtype, percent: C.Amount): Source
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
local function site(feature: string, object: C.Object, subtype: C.Subtype, footprint: Footprint,
                    terrain: C.Terrain, wall: Wall): Site
    return {
        feature = feature, object = object, subtype = subtype, footprint = footprint,
        terrain = terrain, wall = wall,
    }
end

local passes: {Pass} = {
    {
        sources = {
            from(O.shrine1, every, 60), from(O.learningStone, every, 20), from(O.witchHut, every, 15),
            from(O.windmill, every, 10)
        },
        sites = {
            site("arcane_tower", pyramid, landmark.tower, "single", any, wall.none),
            site("magic_mushrooms", pyramid, landmark.air, "single", any, wall.none),
            site("magic_mushrooms", pyramid, landmark.water, "single", any, wall.none),
            site("magic_mushrooms", pyramid, landmark.earth, "single", any, wall.behind),
            site("magic_mushrooms", pyramid, landmark.fire, "single", any, wall.none),
            site("living_skull", pyramid, landmark.skull, "single", any, wall.behind),
            site("potion_fountains", pyramid, landmark.berserker, "single", any, wall.none),
            site("alms_house", pyramid, landmark.alms, "single", terrain.snow, wall.none),
            site("death_chamber", pyramid, landmark.chamber, "single", any, wall.none),
        },
    },
    {
        sources = {from(creatureBank, bank.dwarf, 80), from(O.mysticalGarden, 0, 80), from(O.crypt, 0, 80)},
        sites = {
            site("wild_dwellings", creatureGenerator1, dwelling.gorynych, "both", any, wall.none),
            site("wild_dwellings", creatureGenerator1, dwelling.hellSteed, "left", any, wall.behind),
            site("wild_banks", creatureBank, bank.grotto, "both", any, wall.behind),
            site("junk_merchant", pyramid, landmark.merchant, "both", any, wall.beside),
            site("potion_fountains", pyramid, landmark.venus, "both", any, wall.behind),
            site("mysterious_dwelling", pyramid, landmark.dwelling, "both", any, wall.none),
            site("adventure_cave", pyramid, landmark.cave, "both", any, wall.none),
            site("artificer", pyramid, landmark.workshop, "both", any, wall.none),
            site("freelancers", O.freelancersGuild, 0, "both", any, wall.none),
        },
    },
    {
        sources = {
            from(creatureBank, bank.imp, 70), from(creatureBank, bank.griffin, 70), from(O.rallyFlag, every, 75),
            from(O.marlettoTower, every, 25)},
        sites = {
            site("wild_banks", creatureBank, bank.huntingLodge, "left", any, wall.behind),
            site("school_of_wizardry", pyramid, landmark.school, "left", any, wall.none),
            site("emerald_tower", pyramid, landmark.sacrifice, "left", any, wall.none),
            site("wild_dwellings", creatureGenerator1, dwelling.warZealot, "left", any, wall.none),
            site("wild_dwellings", creatureGenerator1, dwelling.sylvanCentaur, "left", any, wall.none),
            site("wild_dwellings", creatureGenerator1, dwelling.werewolf, "left", any, wall.none),
            site("commander_sanctuary", O.sanctuary, 0, "left", any, wall.none),
        },
    },
    {
        sources = {
            from(creatureBank, bank.imp, 40), from(creatureBank, bank.griffin, 40), from(O.rallyFlag, every, 50),
            from(O.marlettoTower, every, 10)},
        sites = {
            site("elite_dwellings", creatureGenerator1, dwelling.supremeArchangel, "left", any, wall.none),
            site("elite_dwellings", creatureGenerator1, dwelling.lordOfThunder, "left", any, wall.behind),
            site("elite_dwellings", creatureGenerator1, dwelling.hellBaron, "left", any, wall.none),
            site("elite_dwellings", creatureGenerator1, dwelling.darknessDragon, "left", any, wall.none),
            site("elite_dwellings", creatureGenerator1, dwelling.ghostBehemoth, "left", any, wall.none),
            site("elite_dwellings", creatureGenerator1, dwelling.sacredPhoenix, "left", any, wall.none),
        },
    },
    {
        sources = {
            from(creatureBank, bank.medusa, 70), from(creatureBank, bank.cyclops, 70),
            from(creatureBank, bank.naga, 70), from(O.temple, every, 75), from(O.warMachineFactory, every, 75),
            from(O.faerieRing, every, 75), from(O.swanPond, every, 80),
        },
        sites = {
            site("wild_dwellings", creatureGenerator1, dwelling.lavaSharpshooter, "right", terrain.subterranean,
                wall.none),
            site("wild_dwellings", creatureGenerator1, dwelling.arcticSharpshooter, "right", terrain.snow, wall.none),
            site("wild_dwellings", creatureGenerator1, dwelling.nightmare, "right", any, wall.none),
            site("wild_dwellings", creatureGenerator1, dwelling.fireMessenger, "right", any, wall.none),
            site("wild_dwellings", creatureGenerator1, dwelling.santaGremlin, "right", terrain.snow, wall.behind),
            site("wild_dwellings", creatureGenerator1, dwelling.sorceress, "right", any, wall.none),
            site("wild_dwellings", creatureGenerator1, dwelling.dracolich, "right", any, wall.none),
            site("wild_banks", creatureBank, bank.snowGrotto, "right", terrain.snow, wall.behind),
            site("wild_banks", creatureBank, bank.transylvanianTavern, "right", any, wall.none),
            site("wild_banks", creatureBank, bank.homeOfTheBat, "right", any, wall.none),
            site("sphinxes", pyramid, landmark.firstSphinx, "right", terrain.sand, wall.none),
            site("sphinxes", pyramid, landmark.fourthSphinx, "right", terrain.snow, wall.none),
            site("sphinxes", pyramid, landmark.thirdSphinx, "right", terrain.grass, wall.none),
            site("transformation_altar", pyramid, landmark.altar, "right", any, wall.none),
            site("tavern_gambling", O.tavern, 0, "right", any, wall.none),
        },
    },
    {
        sources = {
            from(creatureBank, bank.medusa, 25), from(creatureBank, bank.cyclops, 25),
            from(creatureBank, bank.naga, 25), from(O.faerieRing, every, 40), from(O.swanPond, every, 60)
        },
        sites = {
            site("elite_dwellings", creatureGenerator1, dwelling.diamondDragon, "right", any, wall.none),
            site("elite_dwellings", creatureGenerator1, dwelling.bloodDragon, "right", any, wall.none),
            site("elite_dwellings", creatureGenerator1, dwelling.hellHydra, "right", any, wall.none),
        },
    },
    {
        sources = {from(O.leanTo, every, 10)},
        sites = {site("elite_dwellings", creatureGenerator1, dwelling.azureDragon, "left", terrain.snow, wall.none)},
    },
    {
        sources = {from(O.refugeeCamp, every, 10), from(O.thievesDen, every, 30)},
        sites = {site("elite_dwellings", creatureGenerator1, dwelling.crystalDragon, "left", any, wall.none)},
    },
    {
        sources = {from(O.seaChest, every, 20)},
        sites = {site("wild_banks", creatureBank, bank.lostBottle, "single", any, wall.none)},
    },
    {
        sources = {from(O.dragonUtopia, every, 40)},
        sites = {
            site("palace_of_dreams", pyramid, landmark.palace, "dreams", any, wall.none),
            site("battle_academy", pyramid, landmark.academy, "academy", any, wall.none),
        },
    },
    {
        sources = {from(O.schoolOfWar, every, 60)},
        sites = {
            site("summoning_stones", pyramid, landmark.stones, "both", any, wall.behind),
            site("mirror", pyramid, landmark.mirror, "left", any, wall.behind),
        },
    },
    {
        afterGeneration = true,
        sources = {from(treasureChest, C.chest.ordinary, 50)},
        sites = {
            site("trapped_chests", treasureChest, C.chest.trapped, "single", any, wall.none),
            site("deed_chests", treasureChest, C.chest.deed, "single", any, wall.none),
        },
    },
    {
        afterGeneration = true,
        sources = {from(O.spellScroll, every, 10)},
        sites = {site("spellbook", O.artifact, C.item.spellBook, "single", any, wall.none)},
    },
    {
        afterGeneration = true,
        sources = {from(creatureBank, bank.dragonfly, 80)},
        sites = {
            site("thin_hives", O.windmill, 0, "single", any, wall.none),
            site("thin_hives", O.witchHut, 0, "single", any, wall.none),
            site("thin_hives", O.campfire, 0, "single", any, wall.none),
        },
    },
    {
        afterGeneration = true,
        sources = {
            from(O.resource, C.resource.mercury, 10), from(O.resource, C.resource.sulfur, 10),
            from(O.resource, C.resource.crystal, 10), from(O.resource, C.resource.gems, 10),
            from(O.spellScroll, every, 20)
        },
        sites = {
            site("power_stones", treasureChest, C.chest.magicStone, "single", any, wall.none),
            site("power_stones", treasureChest, C.chest.attackStone, "single", any, wall.none),
            site("power_stones", treasureChest, C.chest.defenseStone, "single", any, wall.none),
            site("power_stones", treasureChest, C.chest.speedStone, "single", any, wall.none),
        },
    },
    {
        sources = {from(O.shrine2, every, 40), from(O.shrine3, every, 40), from(O.idolOfFortune, every, 50)},
        sites = {site("forgotten_shrine", pyramid, landmark.shrine, "single", any, wall.none)},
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
    if source == O.dragonUtopia and ground.water then return false end
    if source == O.seaChest and not bottleFits(old) then return false end
    if dest.wall == wall.beside then return closed(old, -2, 0) end
    if dest.wall == wall.none then return true end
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

local stump, log = O.terrainStump, O.terrainLog
local function fill(square: W.Square)
    if square.blocked or square.entrance then return end
    local above = square.object
    if above and (above.kind == O.event or above.kind == O.hero or above.kind == O.boat) then return end
    square:place(if G.roll(0, 1) == 1 then stump else log, 0)
end

-- What the replacement holds.
local function furnish(new: W.Object, lessons: {C.Skill})
    if new.kind == O.windmill or new.kind == O.campfire then
        new.resource = G.roll(C.resource.wood, C.resource.gems)
        new.amount = if new.kind == O.windmill then 3 + G.roll(0, 3) else 6
    elseif new.kind == O.witchHut then
        new.lesson = lessons[1 + G.roll(0, #lessons - 1)]
    end
end

-- An authored pickup, a chest of artifacts or a large purse stays.
local function replaceable(old: W.Object): boolean
    if old.goal and old.kind == O.resource or old.custom then return false end
    if old.kind == treasureChest then return old.artifact < 0 and old.amount <= 2000 end
    return old.kind ~= O.seaChest or old.artifact < 0
end

local function replaceSource(old: W.Object, chance: C.Amount, sites: {Site}, lessons: {C.Skill})
    if not replaceable(old) or G.roll(0, 99) >= chance then return end
    -- Draw from the legal candidates. A single missing picture or a different
    -- wall does not prevent other conversions on this square.
    local choices: {Site} = {}
    for _, dest in ipairs(sites) do
        if dest.object == creatureGenerator1 and game.victory == C.victory.flagAllCreatureGenerators then continue end
        if suits(old, old.kind, dest) and old:fits(dest.object, dest.subtype) then table.insert(choices, dest) end
    end
    while #choices > 0 do
        local pick = 1 + G.roll(0, #choices - 1)
        local dest = choices[pick]
        choices[pick] = choices[#choices]
        table.remove(choices)
        if dest.object == O.witchHut and #lessons == 0 then continue end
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
    local stones = dest.object == O.sanctuary or (dest.object == treasureChest and Commanders.stoneOf(dest.subtype) ~= nil)
    return commanders or not stones
end

local function run(first: number, last: number)
    local dense = density()
    local commanders = G.provider("commanders") ~= nil and game:creature(C.creature.paladinA) ~= nil
    -- The generator of random maps has already placed the extra sites.
    local placed = game.generated and G.enabled("world_generation")
    local lessons: {C.Skill} = {}
    for id = 0, C.skill.last do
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
            if source.object == creatureBank and source.subtype == bank.dragonfly then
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
