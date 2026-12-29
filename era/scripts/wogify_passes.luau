--!strict
--@library
-- WoG Scripts 78, lines 591-1290. Every pass replaces some objects of a few
-- kinds by a random entry of one table, in the order of the original. An
-- entry only takes part if the option that owns it is on. The option
-- "Replacement frequency" does not scale the chances marked literal.
local api = require("./api")
local o = require("./ids").object

local any = -1
type Site = {number | string}
-- object, subtype, footprint, terrain, wall behind it, corner to the right
-- and below its entrance
type Entry = {option: string, flag: number?, sites: {Site}}
type Source = {object: number, subtype: number, chance: number, literal: boolean?}
export type Pass = {sources: {Source}, table: {Entry}}

local sand, grass, snow, underground = 1, 2, 3, 6

-- Flags of the wog_world module.
local dwellings, elite, banks, hives, sphinxes = 1, 2, 4, 8, 1024
local world = "wog_world"
local site, home, bank = o.newWogObjects, o.creatureGenerator1, o.creatureBank
local sanctuary: Entry = {option="wog_commander_sanctuary", sites={{o.sanctuary,0,"left",any,0,0,0}}}

local passes: {Pass} = {
    {   -- Objects without red squares around their entrance.
        sources = {
            {object=o.shrineOfMagicIncantation, subtype=any, chance=60},
            {object=o.learningStone, subtype=any, chance=20},
            {object=o.witchHut, subtype=any, chance=15},
            {object=o.windmill, subtype=any, chance=10},
        },
        table = {
            {option="wog_arcane_tower", sites={{site,9,"single",any,0,1,0}}},
            {option="wog_magic_mushrooms", sites={
                {site,14,"single",any,0,1,0}, {site,18,"single",any,0,1,0},
                {site,23,"single",any,1,1,0}, {site,29,"single",any,0,1,0}}},
            {option="wog_living_skull", sites={{site,50,"single",any,1,1,0}}},
            {option="wog_potion_fountains", sites={{site,48,"single",any,0,0,0}}},
            {option="wog_alms_house", sites={{site,24,"single",snow,0,1,0}}},
            {option="wog_death_chamber", sites={{site,15,"single",any,0,1,0}}},
        },
    },
    {   -- Red squares on both sides.
        sources = {
            {object=bank, subtype=1, chance=80},
            {object=o.mysticalGarden, subtype=0, chance=80},
            {object=o.crypt, subtype=0, chance=80},
        },
        table = {
            {option=world, flag=dwellings, sites={
                {home,91,"both",any,0,1,0}, {home,99,"left",any,1,1,0}}},
            {option=world, flag=banks, sites={{bank,20,"both",any,1,2,1}}},
            {option="wog_junk_merchant", sites={{site,8,"both",any,2,2,1}}},
            {option="wog_potion_fountains", sites={{site,2,"both",any,1,1,0}}},
            {option="wog_mysterious_dwelling", sites={{site,3,"both",any,0,2,1}}},
            {option="wog_adventure_cave", sites={{site,57,"both",any,0,1,0}}},
            {option="wog_artificer", sites={{site,52,"both",any,0,2,0}}},
            {option="wog_freelancers", sites={{213,0,"both",any,0,1,0}}},
        },
    },
    {   -- A red square on the left.
        sources = {
            {object=bank, subtype=3, chance=70},
            {object=bank, subtype=2, chance=70},
            {object=o.rallyFlag, subtype=any, chance=75},
            {object=o.marlettoTower, subtype=any, chance=25},
        },
        table = {
            {option=world, flag=banks, sites={{bank,11,"left",any,1,1,0}}},
            {option="wog_school_of_wizardry", sites={{site,62,"left",any,0,0,0}}},
            {option="wog_emerald_tower", sites={{site,65,"left",any,0,0,0}}},
            {option=world, flag=dwellings, sites={
                {home,94,"left",any,0,1,0}, {home,96,"left",any,0,0,0}, {home,98,"left",any,0,0,0}}},
            sanctuary,
        },
    },
    {
        sources = {
            {object=bank, subtype=3, chance=40},
            {object=bank, subtype=2, chance=40},
            {object=o.rallyFlag, subtype=any, chance=50},
            {object=o.marlettoTower, subtype=any, chance=10, literal=true},
        },
        table = {
            {option=world, flag=elite, sites={
                {home,80,"left",any,0,1,0}, {home,82,"left",any,1,0,0}, {home,83,"left",any,0,0,0},
                {home,85,"left",any,0,1,0}, {home,86,"left",any,0,1,0}, {home,88,"left",any,0,1,0}}},
        },
    },
    {   -- A red square on the right.
        sources = {
            {object=bank, subtype=4, chance=70},
            {object=bank, subtype=0, chance=70},
            {object=bank, subtype=5, chance=70},
            {object=o.temple, subtype=any, chance=75},
            {object=o.warMachineFactory, subtype=any, chance=75},
            {object=o.faerieRing, subtype=any, chance=75},
            {object=o.swanPond, subtype=any, chance=80},
        },
        table = {
            {option=world, flag=dwellings, sites={
                {home,89,"right",underground,0,1,0}, {home,90,"right",snow,0,1,0},
                {home,92,"right",any,0,1,0}, {home,93,"right",any,0,1,0}, {home,95,"right",snow,1,1,0},
                {home,97,"right",any,0,1,0}, {home,100,"right",any,0,1,0}}},
            {option=world, flag=banks, sites={
                {bank,12,"right",snow,1,2,0}, {bank,17,"right",any,0,1,0}, {bank,18,"right",any,0,1,0}}},
            -- Option 141, lines 966 to 985. The engine serves these objects (era_sphinx.cpp).
            {option=world, flag=sphinxes, sites={
                {site,10,"right",sand,0,1,0}, {site,13,"right",snow,0,1,0}, {site,12,"right",grass,0,1,0}}},
            {option="wog_transformation_altar", sites={{site,20,"right",any,0,1,0}}},
            {option="wog_tavern_gambling", sites={{o.tavern,0,"right",any,0,1,0}}},
        },
    },
    {
        sources = {
            {object=bank, subtype=4, chance=25},
            {object=bank, subtype=0, chance=25},
            {object=bank, subtype=5, chance=25},
            {object=o.faerieRing, subtype=any, chance=40},
            {object=o.swanPond, subtype=any, chance=60},
        },
        table = {
            {option=world, flag=elite, sites={
                {home,81,"right",any,0,1,0}, {home,84,"right",any,0,1,0}, {home,87,"right",any,0,1,0}}},
        },
    },
    {
        sources = {{object=o.leanTo, subtype=any, chance=10, literal=true}},
        table = {{option=world, flag=elite, sites={{home,62,"left",snow,0,1,0}}}},
    },
    {
        sources = {
            {object=o.refugeeCamp, subtype=any, chance=10, literal=true},
            {object=o.denOfThieves, subtype=any, chance=30},
        },
        table = {{option=world, flag=elite, sites={{home,63,"left",any,0,0,0}}}},
    },
    {
        sources = {{object=o.seaChest, subtype=any, chance=20, literal=true}},
        table = {{option=world, flag=banks, sites={{bank,19,"single",any,0,0,0}}}},
    },
    {   -- Both are smaller than a Dragon Utopia. Logs and stumps fill the gaps.
        sources = {{object=o.dragonUtopia, subtype=any, chance=40}},
        table = {
            {option="wog_palace_of_dreams", sites={{site,33,"dreams",any,0,1,0}}},
            {option="wog_battle_academy", sites={{site,32,"academy",any,0,1,0}}},
        },
    },
    {
        sources = {{object=o.schoolOfWar, subtype=any, chance=60}},
        table = {
            {option="wog_summoning_stones", sites={{site,21,"both",any,1,1,0}}},
            {option="wog_mirror", sites={{site,66,"left",any,1,0,0}}},
        },
    },
    {
        sources = {{object=o.treasureChest, subtype=0, chance=50}},
        table = {
            {option="wog_chest", sites={{o.treasureChest,1,"single",any,0,0,0}}},
            {option="wog_chest_ii", sites={{o.treasureChest,5,"single",any,0,0,0}}},
        },
    },
    {
        sources = {{object=o.spellScroll, subtype=any, chance=10, literal=true}},
        table = {{option="wog_spellbook", sites={{o.artifact,0,"single",any,0,0,0}}}},
    },
    {   -- This pass has its own option and also runs without WoGification.
        sources = {{object=bank, subtype=6, chance=80, literal=true}},
        table = {{option=world, flag=hives, sites={
            {o.windmill,0,"single",any,0,1,0}, {o.witchHut,0,"single",any,0,1,0},
            {o.campfire,0,"single",any,0,0,0}}}},
    },
    {
        sources = {
            {object=o.resource, subtype=1, chance=10, literal=true},
            {object=o.resource, subtype=3, chance=10, literal=true},
            {object=o.resource, subtype=4, chance=10, literal=true},
            {object=o.resource, subtype=5, chance=10, literal=true},
            {object=o.spellScroll, subtype=any, chance=20, literal=true},
        },
        table = {{option="stones", sites={
            {o.treasureChest,7,"single",any,0,0,0}, {o.treasureChest,8,"single",any,0,0,0},
            {o.treasureChest,9,"single",any,0,0,0}, {o.treasureChest,10,"single",any,0,0,0}}}},
    },
    {
        sources = {
            {object=o.shrineOfMagicGesture, subtype=any, chance=40},
            {object=o.shrineOfMagicThought, subtype=any, chance=40},
            {object=o.idolOfFortune, subtype=any, chance=50},
        },
        table = {{option="wog_forgotten_shrine", sites={{site,22,"single",any,0,0,0}}}},
    },
}

-- Lines 607 to 1146 skip tables on maps where the generator already placed these objects.
local generatorPasses = 11

-- Fill the pass with this number. After the last one r.run stays false.
local function fill(e: api.ConversionPass, r: api.ConversionPassResult, odds: number?)
    local pass = passes[e.step + 1]
    if not pass then return end
    r.run = true
    -- The new chests get their contents before scrolls and hives are replaced.
    r.seedChests = pass.sources[1].object == o.treasureChest
    if e.placed and e.step < generatorPasses then return end
    local count = 0
    for _, entry in pass.table do
        local setting = api.profile[entry.option]
        -- Bit 2048 of the world changes takes WoG 196 away. Without it the stones follow the commanders.
        local on = if entry.option == "stones"
            then e.stones and not bit32.btest(api.profile.wog_world or 0, 2048)
            else setting ~= nil and (entry.flag == nil or bit32.btest(setting, entry.flag))
        if not on or odds == nil and entry.flag ~= hives then continue end
        for _, row in entry.sites do
            local s = r.sites[count]
            s.object, s.subtype, s.footprint = row[1] :: number, row[2] :: number, row[3] :: any
            s.terrain, s.wall, s.dx, s.dy = row[4] :: number, row[5] :: number, row[6] :: number, row[7] :: number
            count += 1
        end
    end
    if count == 0 then return end
    for i, source in pass.sources do
        local s = r.sources[i - 1]
        s.object, s.subtype = source.object, source.subtype
        s.chance = if source.literal then source.chance else source.chance * (odds or 100) // 100
    end
end

return {fill = fill, passes = passes}
