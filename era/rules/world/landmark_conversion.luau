--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local Draw = require("./world_draws")

local artifact, campfire, pond, bank, dwelling, marletto, utopia = 5, 12, 14, 16, 17, 23, 25
local faerieRing, idol, leanTo, garden, landmark, flag, refugeeCamp, resource = 28, 38, 39, 55, 63, 64, 78, 79
local sanctuary, seaChest, crypt, shrineOne, shrineTwo, shrineThree, scroll = 80, 82, 84, 88, 89, 90, 93
local tavern, temple, thieves, learningStone, chest, factory, warSchool, windmill, witchHut, guild =
    95, 96, 97, 100, 101, 106, 107, 112, 113, 213
local any, sand, grass, snow, underground = -1, 1, 2, 3, 6

type Source = {object: number, subtype: number, percent: number}
type Footprint = "single" | "left" | "right" | "both" | "dreams" | "academy"
type Site = {
    feature: string, object: number, subtype: number, footprint: Footprint,
    terrain: number, wall: number, dx: number, dy: number,
}
type Pass = {sources: {Source}, sites: {Site}, afterGeneration: boolean?}

local function from(object: number, subtype: number, percent: number): Source
    return {object = object, subtype = subtype, percent = percent}
end

-- Keep the entrance E in place when replacing single (E), left (#E),
-- right (E#) and both (#E#) sites. A Utopia has two special footprints.
local function site(feature: string, object: number, subtype: number, footprint: Footprint,
                    terrain: number, wall: number, dx: number, dy: number): Site
    return {
        feature = feature, object = object, subtype = subtype, footprint = footprint,
        terrain = terrain, wall = wall, dx = dx, dy = dy,
    }
end

local passes: {Pass} = {
    {
        sources = {from(shrineOne, any, 60), from(learningStone, any, 20), from(witchHut, any, 15), from(windmill, any, 10)},
        sites = {
            site("arcane_tower", landmark, 9, "single", any, 0, 1, 0),
            site("magic_mushrooms", landmark, 14, "single", any, 0, 1, 0),
            site("magic_mushrooms", landmark, 18, "single", any, 0, 1, 0),
            site("magic_mushrooms", landmark, 23, "single", any, 1, 1, 0),
            site("magic_mushrooms", landmark, 29, "single", any, 0, 1, 0),
            site("living_skull", landmark, 50, "single", any, 1, 1, 0),
            site("potion_fountains", landmark, 48, "single", any, 0, 0, 0),
            site("alms_house", landmark, 24, "single", snow, 0, 1, 0),
            site("death_chamber", landmark, 15, "single", any, 0, 1, 0),
        },
    },
    {
        sources = {from(bank, 1, 80), from(garden, 0, 80), from(crypt, 0, 80)},
        sites = {
            site("wild_dwellings", dwelling, 91, "both", any, 0, 1, 0),
            site("wild_dwellings", dwelling, 99, "left", any, 1, 1, 0),
            site("wild_banks", bank, 20, "both", any, 1, 2, 1),
            site("junk_merchant", landmark, 8, "both", any, 2, 2, 1),
            site("potion_fountains", landmark, 2, "both", any, 1, 1, 0),
            site("mysterious_dwelling", landmark, 3, "both", any, 0, 2, 1),
            site("adventure_cave", landmark, 57, "both", any, 0, 1, 0),
            site("artificer", landmark, 52, "both", any, 0, 2, 0),
            site("freelancers", guild, 0, "both", any, 0, 1, 0),
        },
    },
    {
        sources = {from(bank, 3, 70), from(bank, 2, 70), from(flag, any, 75), from(marletto, any, 25)},
        sites = {
            site("wild_banks", bank, 11, "left", any, 1, 1, 0),
            site("school_of_wizardry", landmark, 62, "left", any, 0, 0, 0),
            site("emerald_tower", landmark, 65, "left", any, 0, 0, 0),
            site("wild_dwellings", dwelling, 94, "left", any, 0, 1, 0),
            site("wild_dwellings", dwelling, 96, "left", any, 0, 0, 0),
            site("wild_dwellings", dwelling, 98, "left", any, 0, 0, 0),
            site("commander_sanctuary", sanctuary, 0, "left", any, 0, 0, 0),
        },
    },
    {
        sources = {from(bank, 3, 40), from(bank, 2, 40), from(flag, any, 50), from(marletto, any, 10)},
        sites = {
            site("elite_dwellings", dwelling, 80, "left", any, 0, 1, 0),
            site("elite_dwellings", dwelling, 82, "left", any, 1, 0, 0),
            site("elite_dwellings", dwelling, 83, "left", any, 0, 0, 0),
            site("elite_dwellings", dwelling, 85, "left", any, 0, 1, 0),
            site("elite_dwellings", dwelling, 86, "left", any, 0, 1, 0),
            site("elite_dwellings", dwelling, 88, "left", any, 0, 1, 0),
        },
    },
    {
        sources = {
            from(bank, 4, 70), from(bank, 0, 70), from(bank, 5, 70), from(temple, any, 75),
            from(factory, any, 75), from(faerieRing, any, 75), from(pond, any, 80),
        },
        sites = {
            site("wild_dwellings", dwelling, 89, "right", underground, 0, 1, 0),
            site("wild_dwellings", dwelling, 90, "right", snow, 0, 1, 0),
            site("wild_dwellings", dwelling, 92, "right", any, 0, 1, 0),
            site("wild_dwellings", dwelling, 93, "right", any, 0, 1, 0),
            site("wild_dwellings", dwelling, 95, "right", snow, 1, 1, 0),
            site("wild_dwellings", dwelling, 97, "right", any, 0, 1, 0),
            site("wild_dwellings", dwelling, 100, "right", any, 0, 1, 0),
            site("wild_banks", bank, 12, "right", snow, 1, 2, 0),
            site("wild_banks", bank, 17, "right", any, 0, 1, 0),
            site("wild_banks", bank, 18, "right", any, 0, 1, 0),
            site("sphinxes", landmark, 10, "right", sand, 0, 1, 0),
            site("sphinxes", landmark, 13, "right", snow, 0, 1, 0),
            site("sphinxes", landmark, 12, "right", grass, 0, 1, 0),
            site("transformation_altar", landmark, 20, "right", any, 0, 1, 0),
            site("tavern_gambling", tavern, 0, "right", any, 0, 1, 0),
        },
    },
    {
        sources = {from(bank, 4, 25), from(bank, 0, 25), from(bank, 5, 25), from(faerieRing, any, 40), from(pond, any, 60)},
        sites = {
            site("elite_dwellings", dwelling, 81, "right", any, 0, 1, 0),
            site("elite_dwellings", dwelling, 84, "right", any, 0, 1, 0),
            site("elite_dwellings", dwelling, 87, "right", any, 0, 1, 0),
        },
    },
    {
        sources = {from(leanTo, any, 10)},
        sites = {site("elite_dwellings", dwelling, 62, "left", snow, 0, 1, 0)},
    },
    {
        sources = {from(refugeeCamp, any, 10), from(thieves, any, 30)},
        sites = {site("elite_dwellings", dwelling, 63, "left", any, 0, 0, 0)},
    },
    {
        sources = {from(seaChest, any, 20)},
        sites = {site("wild_banks", bank, 19, "single", any, 0, 0, 0)},
    },
    {
        sources = {from(utopia, any, 40)},
        sites = {
            site("palace_of_dreams", landmark, 33, "dreams", any, 0, 1, 0),
            site("battle_academy", landmark, 32, "academy", any, 0, 1, 0),
        },
    },
    {
        sources = {from(warSchool, any, 60)},
        sites = {
            site("summoning_stones", landmark, 21, "both", any, 1, 1, 0),
            site("mirror", landmark, 66, "left", any, 1, 0, 0),
        },
    },
    {
        afterGeneration = true,
        sources = {from(chest, 0, 50)},
        sites = {
            site("trapped_chests", chest, 1, "single", any, 0, 0, 0),
            site("deed_chests", chest, 5, "single", any, 0, 0, 0),
        },
    },
    {
        afterGeneration = true,
        sources = {from(scroll, any, 10)},
        sites = {site("spellbook", artifact, 0, "single", any, 0, 0, 0)},
    },
    {
        afterGeneration = true,
        sources = {from(bank, 6, 80)},
        sites = {
            site("thin_hives", windmill, 0, "single", any, 0, 1, 0),
            site("thin_hives", witchHut, 0, "single", any, 0, 1, 0),
            site("thin_hives", campfire, 0, "single", any, 0, 0, 0),
        },
    },
    {
        afterGeneration = true,
        sources = {from(resource, 1, 10), from(resource, 3, 10), from(resource, 4, 10), from(resource, 5, 10), from(scroll, any, 20)},
        sites = {
            site("power_stones", chest, 7, "single", any, 0, 0, 0),
            site("power_stones", chest, 8, "single", any, 0, 0, 0),
            site("power_stones", chest, 9, "single", any, 0, 0, 0),
            site("power_stones", chest, 10, "single", any, 0, 0, 0),
        },
    },
    {
        sources = {from(shrineTwo, any, 40), from(shrineThree, any, 40), from(idol, any, 50)},
        sites = {site("forgotten_shrine", landmark, 22, "single", any, 0, 0, 0)},
    },
}

-- On maps built with these object templates the generator already placed
-- the extra sites. Leave the post-generation conversions available.
local function generated(e: E.WorldPlan, r: E.WorldPlanResult)
    if e.generated then r.scatterLimit = 0 end
end

local features = {"wogify", "wogify_light", "wogify_dense", "thin_hives"}
local function convert(e: E.ConversionPass, r: E.ConversionPassResult)
    if not Draw.owns(features) then return end
    local pass = passes[e.step + 1]
    if not pass then return end
    r.run = true
    r.seedChests = pass.sources[1].object == chest
    if not pass.afterGeneration and e.placed and G.enabled("world_generation") then return end

    local density = if G.enabled("wogify_light") then "wogify_light"
        elseif G.enabled("wogify_dense") then "wogify_dense"
        elseif G.enabled("wogify") then "wogify" else nil
    local count = 0
    for _, dest in ipairs(pass.sites) do
        if not G.enabled(dest.feature) or (not density and dest.feature ~= "thin_hives") then continue end
        if not e.stones and (dest.object == sanctuary or (dest.object == chest and dest.subtype >= 7)) then continue end
        local out = r.sites[count]
        out.object = dest.object
        out.subtype = dest.subtype
        out.footprint = dest.footprint
        out.terrain = dest.terrain
        out.wall = dest.wall
        out.dx = dest.dx
        out.dy = dest.dy
        if dest.object == witchHut then
            out.excluded[C.skill.necromancy] = true
        elseif dest.object == windmill or dest.object == campfire then
            out.firstResource = C.resource.wood
            out.lastResource = C.resource.gems
            out.low = if dest.object == windmill then 3 else 6
            out.high = 6
        end
        count += 1
    end
    if count == 0 then return end

    for i, source in ipairs(pass.sources) do
        local chance = 100 * source.percent
        if source.object == bank and source.subtype == 6 then
            chance = G.measure("chance", chance, {of = "thin_hives"})
        end
        if density then chance = G.measure("chance", chance, {of = density}) end
        local out = r.sources[i - 1]
        out.object = source.object
        out.subtype = source.subtype
        out.chance = chance // 100
        out.keep = 1
    end
end

return table.freeze({convert = convert, generated = generated})
