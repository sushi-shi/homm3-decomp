#include "va.h"

#include <algorithm>
#include <stdlib.h>
#include <string.h>

#include "town.h"

#include "advmgr.h"
#include "adventuremapwindow.h"
#include "castle.h"
#include "creaturetype.h"
#include "cursor.h"
#include "exec.h"
#include "difficulty.h"
#include "game.h"
#include "netmsg.h"
#include "herospec.h"
#include "kb.h"
#include "map_io.h"
#include "mapcell.h"
#include "misc.h"
#include "philai.h"
#include "resourcemanager.h"
#include "terrain.h"
#include "textresource.h"
#include "townmgr.h"

// The weekly growth each horde building adds, in base and upgrade
// pairs; initialize_hordes fills in each upgrade entry and both dwelling
// slots. The bonuses are the Horde Growth column of CRTRAITS.TXT, whose
// 22 nonzero rows are exactly these creatures and their upgrades. The
// loader stores that column in horde_growth_rate, but nothing reads it:
// the game takes the bonus from this table.
DATA(0x006887a0) type_horde_effect town::const_horde_effects[kNumTownTypes][TOWN_HORDE_SLOTS] = {
    { { eCreatureGriffin, 3, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 } },
    { { eCreatureDwarf, 4, 0 }, { eCreatureNone, 0, 0 }, { eCreatureTreefolk, 2, 0 }, { eCreatureNone, 0, 0 } },
    { { eCreatureStoneGargoyle, 4, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 } },
    { { eCreatureImp, 8, 0 }, { eCreatureNone, 0, 0 }, { eCreatureHellHound, 3, 0 }, { eCreatureNone, 0, 0 } },
    { { eCreatureSkeleton, 6, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 } },
    { { eCreatureTroglodyte, 7, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 } },
    { { eCreatureGoblin, 8, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 } },
    { { eCreatureGnoll, 6, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 } },
    { { eCreaturePixie, 10, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 } }
};

// A map event uses the editor's 41 building slots. Convert each set
// bit to the corresponding bit in the town's building mask. Each of
// the first five dwellings has a slot for a horde building, even if
// the town has none at that tier. A dash means MAX_BUILDING_TYPE.
//
//                     tier 1     tier 2     tier 3
//   editor slots     22 23 24   25 26 27   28 29 30
//   Castle IDs       30 37  -   31 38  -   32 39 18
//   Rampart IDs      30 37  -   31 38 18   32 39  -
DATA(0x006888c0) int g_eventBuildingIds[kNumTownTypes][TOWN_EVENT_BUILDING_SLOTS] = {
    { // Castle
        HALL_TOWN_ID, HALL_CITY_ID, HALL_CAPITOL_ID,
        CASTLE_FORT_ID, CASTLE_CITADEL_ID, CASTLE_CASTLE_ID,
        TAVERN_ID, BLACKSMITH_ID,
        MARKETPLACE_ID, MARKETPLACE_SILO_ID, MAX_BUILDING_TYPE,
        MAGE_GUILD_ID, MAGE_GUILD2_ID, MAGE_GUILD3_ID,
        MAGE_GUILD4_ID, MAGE_GUILD5_ID,
        DOCK_ID, HOLY_GRAIL_ID,
        const_lighthouse, const_brotherhood_of_the_sword,
        const_horse_stable, MAX_BUILDING_TYPE,
        DWELLING_0_ID, DWELLING_0_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_1_ID, DWELLING_1_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_2_ID, DWELLING_2_UPG_ID, HORDE_ID,
        DWELLING_3_ID, DWELLING_3_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_4_ID, DWELLING_4_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_5_ID, DWELLING_5_UPG_ID,
        DWELLING_6_ID, DWELLING_6_UPG_ID
    },
    { // Rampart
        HALL_TOWN_ID, HALL_CITY_ID, HALL_CAPITOL_ID,
        CASTLE_FORT_ID, CASTLE_CITADEL_ID, CASTLE_CASTLE_ID,
        TAVERN_ID, BLACKSMITH_ID,
        MARKETPLACE_ID, MARKETPLACE_SILO_ID, MAX_BUILDING_TYPE,
        MAGE_GUILD_ID, MAGE_GUILD2_ID, MAGE_GUILD3_ID,
        MAGE_GUILD4_ID, MAGE_GUILD5_ID,
        DOCK_ID, HOLY_GRAIL_ID,
        const_mystic_garden, const_rainbow,
        const_treasury, MAX_BUILDING_TYPE,
        DWELLING_0_ID, DWELLING_0_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_1_ID, DWELLING_1_UPG_ID, HORDE_ID,
        DWELLING_2_ID, DWELLING_2_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_3_ID, DWELLING_3_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_4_ID, DWELLING_4_UPG_ID, HORDE_2_ID,
        DWELLING_5_ID, DWELLING_5_UPG_ID,
        DWELLING_6_ID, DWELLING_6_UPG_ID
    },
    { // Tower
        HALL_TOWN_ID, HALL_CITY_ID, HALL_CAPITOL_ID,
        CASTLE_FORT_ID, CASTLE_CITADEL_ID, CASTLE_CASTLE_ID,
        TAVERN_ID, BLACKSMITH_ID,
        MARKETPLACE_ID, MARKETPLACE_SILO_ID, ARTIFACT_MERCHANTS_ID,
        MAGE_GUILD_ID, MAGE_GUILD2_ID, MAGE_GUILD3_ID,
        MAGE_GUILD4_ID, MAGE_GUILD5_ID,
        DOCK_ID, HOLY_GRAIL_ID,
        const_library, const_wall_of_glyphic_knowledge,
        const_watchtower, MAX_BUILDING_TYPE,
        DWELLING_0_ID, DWELLING_0_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_1_ID, DWELLING_1_UPG_ID, HORDE_ID,
        DWELLING_2_ID, DWELLING_2_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_3_ID, DWELLING_3_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_4_ID, DWELLING_4_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_5_ID, DWELLING_5_UPG_ID,
        DWELLING_6_ID, DWELLING_6_UPG_ID
    },
    { // Inferno
        HALL_TOWN_ID, HALL_CITY_ID, HALL_CAPITOL_ID,
        CASTLE_FORT_ID, CASTLE_CITADEL_ID, CASTLE_CASTLE_ID,
        TAVERN_ID, BLACKSMITH_ID,
        MARKETPLACE_ID, MARKETPLACE_SILO_ID, MAX_BUILDING_TYPE,
        MAGE_GUILD_ID, MAGE_GUILD2_ID, MAGE_GUILD3_ID,
        MAGE_GUILD4_ID, MAGE_GUILD5_ID,
        DOCK_ID, HOLY_GRAIL_ID,
        const_brimstone_stormclouds, const_castle_gate,
        const_order_of_pain, MAX_BUILDING_TYPE,
        DWELLING_0_ID, DWELLING_0_UPG_ID, HORDE_ID,
        DWELLING_1_ID, DWELLING_1_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_2_ID, DWELLING_2_UPG_ID, HORDE_2_ID,
        DWELLING_3_ID, DWELLING_3_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_4_ID, DWELLING_4_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_5_ID, DWELLING_5_UPG_ID,
        DWELLING_6_ID, DWELLING_6_UPG_ID
    },
    { // Necropolis
        HALL_TOWN_ID, HALL_CITY_ID, HALL_CAPITOL_ID,
        CASTLE_FORT_ID, CASTLE_CITADEL_ID, CASTLE_CASTLE_ID,
        TAVERN_ID, BLACKSMITH_ID,
        MARKETPLACE_ID, MARKETPLACE_SILO_ID, MAX_BUILDING_TYPE,
        MAGE_GUILD_ID, MAGE_GUILD2_ID, MAGE_GUILD3_ID,
        MAGE_GUILD4_ID, MAGE_GUILD5_ID,
        DOCK_ID, HOLY_GRAIL_ID,
        const_shroud_generator, const_necromancy_amplifier,
        const_skeleton_transformer, MAX_BUILDING_TYPE,
        DWELLING_0_ID, DWELLING_0_UPG_ID, HORDE_ID,
        DWELLING_1_ID, DWELLING_1_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_2_ID, DWELLING_2_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_3_ID, DWELLING_3_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_4_ID, DWELLING_4_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_5_ID, DWELLING_5_UPG_ID,
        DWELLING_6_ID, DWELLING_6_UPG_ID
    },
    { // Dungeon
        HALL_TOWN_ID, HALL_CITY_ID, HALL_CAPITOL_ID,
        CASTLE_FORT_ID, CASTLE_CITADEL_ID, CASTLE_CASTLE_ID,
        TAVERN_ID, BLACKSMITH_ID,
        MARKETPLACE_ID, MARKETPLACE_SILO_ID, ARTIFACT_MERCHANTS_ID,
        MAGE_GUILD_ID, MAGE_GUILD2_ID, MAGE_GUILD3_ID,
        MAGE_GUILD4_ID, MAGE_GUILD5_ID,
        DOCK_ID, HOLY_GRAIL_ID,
        const_mana_vortex, const_portal_of_summoning,
        const_academy_of_battle_scholars, MAX_BUILDING_TYPE,
        DWELLING_0_ID, DWELLING_0_UPG_ID, HORDE_ID,
        DWELLING_1_ID, DWELLING_1_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_2_ID, DWELLING_2_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_3_ID, DWELLING_3_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_4_ID, DWELLING_4_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_5_ID, DWELLING_5_UPG_ID,
        DWELLING_6_ID, DWELLING_6_UPG_ID
    },
    { // Stronghold
        HALL_TOWN_ID, HALL_CITY_ID, HALL_CAPITOL_ID,
        CASTLE_FORT_ID, CASTLE_CITADEL_ID, CASTLE_CASTLE_ID,
        TAVERN_ID, BLACKSMITH_ID,
        MARKETPLACE_ID, MARKETPLACE_SILO_ID, MAX_BUILDING_TYPE,
        MAGE_GUILD_ID, MAGE_GUILD2_ID, MAGE_GUILD3_ID,
        MAGE_GUILD4_ID, MAGE_GUILD5_ID,
        DOCK_ID, HOLY_GRAIL_ID,
        const_escape_tunnel, const_freelancers_guild,
        const_ballista_works, const_hall_of_valhalla,
        DWELLING_0_ID, DWELLING_0_UPG_ID, HORDE_ID,
        DWELLING_1_ID, DWELLING_1_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_2_ID, DWELLING_2_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_3_ID, DWELLING_3_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_4_ID, DWELLING_4_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_5_ID, DWELLING_5_UPG_ID,
        DWELLING_6_ID, DWELLING_6_UPG_ID
    },
    { // Fortress
        HALL_TOWN_ID, HALL_CITY_ID, HALL_CAPITOL_ID,
        CASTLE_FORT_ID, CASTLE_CITADEL_ID, CASTLE_CASTLE_ID,
        TAVERN_ID, BLACKSMITH_ID,
        MARKETPLACE_ID, MARKETPLACE_SILO_ID, MAX_BUILDING_TYPE,
        MAGE_GUILD_ID, MAGE_GUILD2_ID, MAGE_GUILD3_ID,
        MAGE_GUILD4_ID, MAGE_GUILD5_ID,
        DOCK_ID, HOLY_GRAIL_ID,
        const_defense_cage, const_blood_obelisk,
        const_glyphs_of_fear, MAX_BUILDING_TYPE,
        DWELLING_0_ID, DWELLING_0_UPG_ID, HORDE_ID,
        DWELLING_1_ID, DWELLING_1_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_2_ID, DWELLING_2_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_3_ID, DWELLING_3_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_4_ID, DWELLING_4_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_5_ID, DWELLING_5_UPG_ID,
        DWELLING_6_ID, DWELLING_6_UPG_ID
    },
    { // Conflux
        HALL_TOWN_ID, HALL_CITY_ID, HALL_CAPITOL_ID,
        CASTLE_FORT_ID, CASTLE_CITADEL_ID, CASTLE_CASTLE_ID,
        TAVERN_ID, BLACKSMITH_ID,
        MARKETPLACE_ID, MARKETPLACE_SILO_ID, ARTIFACT_MERCHANTS_ID,
        MAGE_GUILD_ID, MAGE_GUILD2_ID, MAGE_GUILD3_ID,
        MAGE_GUILD4_ID, MAGE_GUILD5_ID,
        DOCK_ID, HOLY_GRAIL_ID,
        MAGIC_UNIVERSITY_ID, MAX_BUILDING_TYPE,
        MAX_BUILDING_TYPE, MAX_BUILDING_TYPE,
        DWELLING_0_ID, DWELLING_0_UPG_ID, HORDE_ID,
        DWELLING_1_ID, DWELLING_1_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_2_ID, DWELLING_2_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_3_ID, DWELLING_3_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_4_ID, DWELLING_4_UPG_ID, MAX_BUILDING_TYPE,
        DWELLING_5_ID, DWELLING_5_UPG_ID,
        DWELLING_6_ID, DWELLING_6_UPG_ID
    }
};

// Base building and upgrade pairs follow the columns of const_horde_effects.
DATA(0x00642e20)
const type_building_id g_hordeBuildings[] = {
    HORDE_ID, HORDE_UPG_ID, HORDE_2_ID, HORDE_2_UPG_ID
};

DATA(0x006aa5f0) int bEnteringTown = 0;

DATA(0x006a8bb8)
__int64 town::included_buildings[kNumTownTypes][MAX_BUILDING_TYPE];

// Saves before version 25 use a fixed-size town name.
const int g_townNameFixedLength = 13;

VA(0x005bcd60, 0x586)
DC_ADDRESS(0x165628, 0x360)
MAC_ADDRESS(0x1b1c9c, 0x5f4)
DC_LOC(458, 152)
int town::load(TAbstractFile* infile, int saveVersion)
{
    int spell;
    char char_buffer;
    unsigned char uchar_buffer;
    int count;
    int nameLength;
    unsigned char inBuf[kNumSpells];

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    id = char_buffer;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    playerOwner = char_buffer;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    builtThisTurn = char_buffer;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    threatening_heroes = char_buffer;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    townType = char_buffer;
    count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    mapX = uchar_buffer;
    count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    mapY = uchar_buffer;
    count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    mapZ = uchar_buffer;
    count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    boatX = uchar_buffer;
    count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    boatY = uchar_buffer;

    count = town_army.load(infile);
    if (count < 0)
        return -1;

    garrisonHero = load_hero_id(infile, saveVersion);
    occupyingHero = load_hero_id(infile, saveVersion);

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    mageLevel = char_buffer;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    bIsGrouped = char_buffer;

    if (saveVersion >= SAVE_FORMAT_FIRST_AB) {
        nameLength = read_ushort(infile);
        infile->read(gText, nameLength);
        gText[nameLength] = 0;
        cName = gText;
    } else {
        infile->read(gText, g_townNameFixedLength);
        cName = gText;
    }

    count = infile->read(population, sizeof(population));
    if (count < sizeof(population))
        return -1;
    infile->read(generator_bonus, sizeof(generator_bonus));
    count = infile->read(maxTownSpellAvailable, sizeof(maxTownSpellAvailable));
    if (count < sizeof(maxTownSpellAvailable))
        return -1;
    count = infile->read(&populationMask, sizeof(populationMask));
    if (count < sizeof(populationMask))
        return -1;
    count = infile->read(&full_building_mask, sizeof(full_building_mask));
    if (count < sizeof(full_building_mask))
        return -1;
    count = infile->read(&legal_buildings, sizeof(legal_buildings));
    if (count < sizeof(legal_buildings))
        return -1;
    count = infile->read(townSpells, sizeof(townSpells));
    if (count < sizeof(townSpells))
        return -1;

    count = infile->read(inBuf, sizeof(inBuf));
    if (count < sizeof(inBuf))
        return -1;
    for (spell = 0; spell < kNumSpells; ++spell) {
        SpellDisabledMask[spell] =
            (inBuf[spell / 8] & (1 << (spell % 8))) != 0;
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    ManaVortexFull = (char_buffer & 1) != 0;
    pond_amount = (char_buffer >> 1) & 7;
    pond_resource = static_cast<EGameResource>(char_buffer >> 4);

    count = infile->read(&summoningType, sizeof(summoningType));
    if (count < sizeof(summoningType))
        return -1;
    count = infile->read(&summoningPopulation, sizeof(summoningPopulation));
    if (count < sizeof(summoningPopulation))
        return -1;
    return 0;
}

// The spell mask occupies 70 bytes in a save, although only the first
// nine bytes contain spell bits.
VA(0x005bd2f0, 0x402)
DC_ADDRESS(0x165988, 0x3d4)
MAC_ADDRESS(0x1b2290, 0x5e8)
OD_ADDRESS(0x6ce930, 0x516)
DC_LOC(616, 140)
int town::save(TAbstractFile* outfile)
{
    int spell;
    char char_buffer;
    unsigned char uchar_buffer;
    int count;
    unsigned char outBuf[kNumSpells];

    char_buffer = id;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    char_buffer = playerOwner;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    char_buffer = builtThisTurn;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    char_buffer = threatening_heroes;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    char_buffer = townType;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    uchar_buffer = mapX;
    count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    uchar_buffer = mapY;
    count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    uchar_buffer = mapZ;
    count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    uchar_buffer = boatX;
    count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    uchar_buffer = boatY;
    count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;

    count = town_army.save(outfile);
    if (count < 0)
        return -1;

    char_buffer = garrisonHero;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    char_buffer = occupyingHero;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    char_buffer = mageLevel;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    char_buffer = bIsGrouped;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    write_ushort(outfile, cName.length());
    outfile->write(cName.c_str(), cName.length());

    count = outfile->write(population, sizeof(population));
    if (count < sizeof(population))
        return -1;
    outfile->write(generator_bonus, sizeof(generator_bonus));
    count = outfile->write(maxTownSpellAvailable, sizeof(maxTownSpellAvailable));
    if (count < sizeof(maxTownSpellAvailable))
        return -1;
    count = outfile->write(&populationMask, sizeof(populationMask));
    if (count < sizeof(populationMask))
        return -1;
    count = outfile->write(&full_building_mask, sizeof(full_building_mask));
    if (count < sizeof(full_building_mask))
        return -1;
    count = outfile->write(&legal_buildings, sizeof(legal_buildings));
    if (count < sizeof(legal_buildings))
        return -1;
    count = outfile->write(townSpells, sizeof(townSpells));
    if (count < sizeof(townSpells))
        return -1;

    memset(outBuf, 0, sizeof(outBuf));
    for (spell = 0; spell < kNumSpells; ++spell) {
        if (SpellDisabledMask[spell])
            outBuf[spell / 8] |= 1 << (spell % 8);
    }
    count = outfile->write(outBuf, sizeof(outBuf));
    if (count < sizeof(outBuf))
        return -1;

    char_buffer = ManaVortexFull;
    char_buffer |= (pond_amount & 7) << 1;
    char_buffer |= (pond_resource & 7) << 4;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    count = outfile->write(&summoningType, sizeof(summoningType));
    if (count < sizeof(summoningType))
        return -1;
    count = outfile->write(&summoningPopulation, sizeof(summoningPopulation));
    if (count < sizeof(summoningPopulation))
        return -1;
    return 0;
}

VA(0x005bd700, 0x47)
DC_ADDRESS(0x165d5c, 0x46)
MAC_ADDRESS(0x1b2878, 0x74)
OD_ADDRESS(0x6cef90, 0x74)
DC_LOC(761, 15)
int town::GetPortraitFrame(bool is_small) const
{
    int frame;
    if (HasBuilding(CASTLE_FORT_ID, true))
        frame = townType * 2;
    else
        frame = townType * 2 + kNumTownTypes * 2;

    if (builtThisTurn)
        frame++;
    if (is_small)
        frame += 2;
    return frame;
}

VA(0x005bd750, 0x188)
DC_ADDRESS(0x165da4, 0xfc)
MAC_ADDRESS(0x1b28ec, 0x29c)
OD_ADDRESS(0x6cf030, 0x1fb)
DC_LOC(779, 17)
void town::SetSummoningGenerator()
{
    int i;
    std::vector<int> generators;
    generator thisGenerator;

    for (i = 0; i < gpGame->generatorPool.size(); ++i) {
        if (gpGame->generatorPool[i].get_owner() == playerOwner)
            generators.push_back(i);
    }

    if (generators.size() == 0) {
        summoningType = eCreatureNone;
        return;
    }

    thisGenerator = gpGame->generatorPool[
        generators[Random(0, generators.size() - 1)]];

    int creatureCount = 0;
    for (i = 0; i < GENERATOR_CREATURE_SLOTS; ++i) {
        if (thisGenerator.type[i] != eCreatureNone)
            ++creatureCount;
    }

    if (creatureCount == 0)
        return;
    creatureCount = rand() % creatureCount;
    for (i = 0; i < GENERATOR_CREATURE_SLOTS; ++i) {
        if (thisGenerator.type[i] != eCreatureNone
            && creatureCount-- == 0)
            break;
    }
    summoningType = thisGenerator.type[i];
    summoningPopulation = akCreatureTypeTraits[summoningType].growthRate;
}

VA(0x005bd8e0, 0x551)
DC_ADDRESS(0x165ea0, 0x568)
MAC_ADDRESS(0x1b2b88, 0x700)
OD_ADDRESS(0x6cf2b0, 0x59a)
DC_LOC(798, 95)
void town::ApplySpecialBuildingEffect(hero* townHero)
{
    if (townType == eTownDungeon && ManaVortexFull
        && HasBuilding(const_mana_vortex, false)) {
        int maxMana = townHero->GetMaxMana() * 2;
        if (townHero->mana < maxMana) {
            if (gpGame->IsLocalHuman(playerOwner))
                NormalDialog((*GameText)[GENERAL_TEXT_MANA_VORTEX_VISIT], // Mana Vortex
                             NORMAL_DIALOG_DEFAULT);
            townHero->mana = static_cast<short>(maxMana);
            ManaVortexFull = false;
        }
    }

    if (townType == eTownCastle && HasBuilding(STABLES_ID, false)
        && !(townHero->flags & hero::HERO_FLAG_VISITED_STABLES)) {
        townHero->flags |= hero::HERO_FLAG_VISITED_STABLES;
        townHero->maxMobility += stables_bonus;
        townHero->currMobility += stables_bonus;
        if (gpGame->IsLocalHuman(townHero->playerOwner))
            NormalDialog((*GameText)[GENERAL_TEXT_STABLES_VISIT], // Stables
                         NORMAL_DIALOG_DEFAULT);
    }

    if (townType == eTownTower && HasBuilding(WALL_OF_GLYPHIC_KNOWLEDGE_ID, false)
        && townHero->TownSpecialGrantedMask[id] == 0) {
        townHero->TownSpecialGrantedMask[id] = true;
        townHero->AdjustPrimarySkill(ePriSkillKnowledge, 1);
        if (gpGame->IsLocalHuman(townHero->playerOwner))
            NormalDialog(
                (*GameText)[GENERAL_TEXT_WALL_OF_KNOWLEDGE_VISIT], // Wall of Knowledge
                NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                RES_PRIMARY_SKILL_KNOWLEDGE, 1);
    }

    if (townType == eTownInferno && HasBuilding(ORDER_OF_PAIN_ID, false)
        && townHero->TownSpecialGrantedMask[id] == 0) {
        townHero->TownSpecialGrantedMask[id] = true;
        townHero->AdjustPrimarySkill(ePriSkillPower, 1);
        if (gpGame->IsLocalHuman(townHero->playerOwner))
            NormalDialog(
                (*GameText)[GENERAL_TEXT_ORDER_OF_FIRE_VISIT], // Order of Fire
                NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                RES_PRIMARY_SKILL_POWER, 1);
    }

    if (townType == eTownDungeon && HasBuilding(const_academy_of_battle_scholars, false)
        && townHero->TownSpecialGrantedMask[id] == 0) {
        int experience = static_cast<int>(
            townHero->GetExperienceBonusFactor() * 1000.0f);
        if (gpGame->IsLocalHuman(townHero->playerOwner))
            NormalDialog(
                (*GameText)[GENERAL_TEXT_BATTLE_SCHOLAR_ACADEMY_VISIT], // Battle Scholar Academy
                NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                RES_EXPERIENCE, experience);
        townHero->TownSpecialGrantedMask[id] = true;
        townHero->GiveExperience(experience);
    }

    if (townType == eTownStronghold && HasBuilding(const_hall_of_valhalla, false)
        && townHero->TownSpecialGrantedMask[id] == 0) {
        if (gpGame->IsLocalHuman(townHero->playerOwner))
            NormalDialog(
                (*GameText)[GENERAL_TEXT_HALL_OF_VALHALLA_VISIT], // Hall of Valhalla
                NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                RES_PRIMARY_SKILL_ATTACK, 1);
        townHero->TownSpecialGrantedMask[id] = true;
        townHero->AdjustPrimarySkill(ePriSkillAttack, 1);
    }

    if (townType == eTownFortress && HasBuilding(DEFENSE_CAGE_ID, false)
        && townHero->TownSpecialGrantedMask[id] == 0) {
        if (gpGame->IsLocalHuman(townHero->playerOwner))
            NormalDialog(
                (*GameText)[GENERAL_TEXT_CAGE_OF_WARLORDS_VISIT], // Cage of Warlords
                NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                RES_PRIMARY_SKILL_DEFENSE, 1);
        townHero->TownSpecialGrantedMask[id] = true;
        townHero->AdjustPrimarySkill(ePriSkillDefense, 1);
    }
}

VA(0x005bde80, 0xD4)
DC_ADDRESS(0x166408, 0xa8)
MAC_ADDRESS(0x1b3288, 0xd0)
OD_ADDRESS(0x6cf9b0, 0x142)
DC_LOC(895, 29)
town::town()
{
    townType = eTownCastle;
    pond_amount = 0;
    pond_resource = const_no_resource;
    id = 0;
    mapX = 0;
    mapY = 0;
    mapZ = 0;
    occupyingHero = eHeroNone;
    populationMask = bitNumber[HALL_VILLAGE_ID];
    full_building_mask = populationMask;
    mageLevel = 0;
    playerOwner = NO_PLAYER;
    garrisonHero = eHeroNone;
    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        town_army.armies[slot] = eCreatureNone;
    }
    builtThisTurn = 0;
    ManaVortexFull = true;
    summoningType = eCreatureNone;
}

VA(0x005bdf60, 0x76)
DC_ADDRESS(0x1664b0, 0x9c)
MAC_ADDRESS(0x1b3358, 0xbc)
DC_LOC(930, 33)
void town::initialize_hordes()
{
    type_horde_effect* effect;
    type_horde_effect* upgrade;
    short typeIndex;
    short entry;
    short slot;
    TCreatureType creature;
    for (typeIndex = 0; typeIndex < kNumTownTypes; typeIndex++) {
        for (entry = 0; entry < TOWN_HORDE_SLOTS; entry += 2) {
            effect = &const_horde_effects[typeIndex][entry];
            upgrade = &const_horde_effects[typeIndex][entry + 1];
            creature = effect->creature;
            for (slot = 0; slot <= kNumCreatureTypesPerTown; slot++) {
                if (creature == gDwellingType[typeIndex][slot])
                    break;
            }
            if (slot <= kNumCreatureTypesPerTown) {
                effect->dwelling = slot;
                slot += kNumCreatureTypesPerTown;
                upgrade->creature = gDwellingType[typeIndex][slot];
                upgrade->dwelling = slot;
                upgrade->bonus = effect->bonus;
            }
        }
    }
}

VA(0x005bdfe0, 0x4E)
DC_ADDRESS(0x16654c, 0x54)
MAC_ADDRESS(0x1b3414, 0x4c)
OD_ADDRESS(0x6cfcb0, 0x47)
DC_LOC(967, 2)
int town::HasGarrison()
{
    return occupyingHero >= 0 || get_army().HasCreatures();
}

VA(0x005be030, 0x1D3)
DC_ADDRESS(0x1665a0, 0xe8)
MAC_ADDRESS(0x1b3460, 0x204)
OD_ADDRESS(0x6cfd10, 0x1b7)
DC_LOC(976, 37)
void town::GiveSpells(hero* forceHero) const
{
    if (!forceHero && occupyingHero == eHeroNone && garrisonHero == eHeroNone)
        return;

    hero* currentHero = NULL;
    for (int heroIndex = 0; heroIndex < 2 - (forceHero != NULL); heroIndex++) {
        if (forceHero)
            currentHero = forceHero;
        else
            currentHero = gpGame->GetHero(
                heroIndex == 0 ? occupyingHero : garrisonHero);
        if (!currentHero)
            continue;
        if (!currentHero->IsWieldingArtifact(eArtifactSpellbook))
            continue;
        if (!HasBuilding(MAGE_GUILD_ID, true))
            continue;
        if (townType == eTownConflux && HasBuilding(HOLY_GRAIL_ID, true)) {
            // SoD 3.1 (replaced in Complete): The Grail taught every enabled
            // spell. Version 3.2 applies Wisdom and excludes Titan's Lightning Bolt.
            for (int spell = 0; spell < kNumSpells; ++spell) {
                if (SpellDisabledMask[spell])
                    continue;
                if (akSpellTraits[spell].m_level
                        >= currentHero->SSLevel[eSecSkillWisdom]
                            + (MAX_SPELL_LEVEL_WITHOUT_WISDOM + 1))
                    continue;
                if (spell == eSpellTitansLightningBolt)
                    continue;
                currentHero->AddSpell(spell);
            }
            continue;
        }
        for (int level = 0;
             level < currentHero->SSLevel[eSecSkillWisdom]
                         + MAX_SPELL_LEVEL_WITHOUT_WISDOM
                 && level <= mageLevel;
             ++level) {
            for (int slot = 0; slot < maxTownSpellAvailable[level]; ++slot)
                currentHero->AddSpell(townSpells[level][slot]);
        }
    }
}

VA(0x005be210, 0xC0)
DC_ADDRESS(0x166688, 0x98)
MAC_ADDRESS(0x1b3664, 0x104)
DC_LOC(1020, 30)
void town::View(int bAlreadyFaded)
{
    bEnteringTown = 1;
    if (giHighMemBuffer + 1300 > ADV_HIGH_MEMORY_THRESHOLD)
        gAdvDisposeLevel = ADV_KEEP_GRAPHICS_HIGH_MEMORY;
    else if (giHighMemBuffer + 1300 > 800)
        gAdvDisposeLevel = ADV_KEEP_GRAPHICS;

    gpTownManager->SetTown(this);
    gpExec->CallManager(gpTownManager);

    THeroID heroId = gpTownManager->currTown->occupyingHero;
    if (heroId != eHeroNone) {
        hero* visitingHero = gpGame->GetHero(heroId);
        if (visitingHero->playerOwner == giCurWatchPlayer)
            gpAdvManager->SetHeroContext(visitingHero->id);
    }
    gAdvDisposeLevel = ADV_RELEASE_GRAPHICS;
    bEnteringTown = 0;
}

VA(0x005be2d0, 0xB3)
DC_ADDRESS(0x166720, 0x10c)
MAC_ADDRESS(0x1b3768, 0x134)
DC_LOC(1058, 31)
void town::Deallocate()
{
    playerData* player = &gpGame->player[playerOwner];
    int i;
    int slot = -1;
    for (i = 0; i < player->numTowns; i++) {
        if (player->towns[i] == id)
            slot = i;
    }
    for (i = slot; i < player->numTowns - 1; i++)
        player->towns[i] = player->towns[i + 1];
    player->towns[player->numTowns - 1] = NO_TOWN_ID;
    if (player->currTown == id)
        player->currTown = NO_TOWN_ID;
    player->numTowns--;
    gpAdvManager->advWindow->UpdateTownLocators(0);
    gpGame->townPool[id].playerOwner = NO_PLAYER;
    playerOwner = NO_PLAYER;
}

VA(0x005be390, 0xB7)
DC_ADDRESS(0x16682c, 0x38)
MAC_ADDRESS(0x1b389c, 0x74)
DC_LOC(1094, 14)
void town::remove_garrison_hero()
{
    if (garrisonHero < 0)
        return;
    hero* pGarrisonHero = gpGame->GetHero(garrisonHero);
    occupyingHero = garrisonHero;
    garrisonHero = eHeroNone;
    PlaceInMap(pGarrisonHero->id, playerOwner, false);
}

// Hide the visitor in the garrison and move the former garrison hero
// onto the map.
VA(0x005be450, 0x1AC)
DC_ADDRESS(0x166864, 0xea)
MAC_ADDRESS(0x1b3910, 0x1ac)
DC_LOC(1111, 34)
void town::SwapHeroes()
{
    hero* pGarrisonHero = gpGame->GetHero(garrisonHero);
    hero* visitingHero = gpGame->GetHero(occupyingHero);
    int i;

    std::swap(garrisonHero, occupyingHero);

    int rosterIndex = gpCurPlayer->FindHero(visitingHero->id);
    gpGame->record_hide_hero(visitingHero, visitingHero->playerOwner, false);
    visitingHero->restore_cell();

    SendMapChange(&CMCHideHero(visitingHero->id));

    for (i = rosterIndex; i < gpCurPlayer->numHeroes - 1; ++i)
        gpCurPlayer->heroes[i] = gpCurPlayer->heroes[i + 1];
    --gpCurPlayer->numHeroes;
    gpCurPlayer->heroes[gpCurPlayer->numHeroes] = eHeroNone;

    if (gpCurPlayer->currHero == visitingHero->id) {
        gpCurPlayer->currHero = eHeroNone;
        if (giCurPlayer == visitingHero->playerOwner) {
            gpAdvManager->cursorVisible = false;
            gpAdvManager->bCurHeroMobile = false;
        }
    }

    PlaceInMap(pGarrisonHero->id, playerOwner, false);
}

// Assign fixed spells first, then draw from the remaining spells by
// weight. Reserve one extra spell at each level for the Tower library.
VA(0x005be600, 0x32A)
DC_ADDRESS(0x166950, 0x214)
MAC_ADDRESS(0x1b3abc, 0x298)
DC_LOC(1150, 51)
void town::initialize_spells(const TownExtra* townSetup)
{
    int level;
    int slot;
    int totalWeight;
    SpellID spell;
    std::bitset<kNumSpells> prohibited;
    for (spell = eSpellSummonBoat; spell < kNumSpells; spell = SpellID(spell + 1)) {
        prohibited[spell] =
            SpellDisabledMask[spell] || gpGame->m_spellDisabledInfo[spell];
    }

    for (level = 1; level <= MAGE_GUILD_LEVELS; ++level) {
        for (slot = 0; slot < gSpellLimits[level - 1] + 1; ++slot) {
            totalWeight = 0;
            for (spell = eSpellSummonBoat; spell < kNumSpells;
                 spell = SpellID(spell + 1)) {
                if (!prohibited[spell]
                    && akSpellTraits[spell].m_level == level) {
                    totalWeight +=
                        akSpellTraits[spell].m_townGetsItChance[townType];
                    if (townSetup->m_fixedSpells[spell]) {
                        townSpells[level - 1][slot] = spell;
                        prohibited[spell] = true;
                        break;
                    }
                }
            }

            if (spell < kNumSpells)
                continue;
            if (totalWeight == 0) {
                townSpells[level - 1][slot] = eSpellNone;
                continue;
            }
            totalWeight = Random(1, totalWeight);
            for (spell = eSpellSummonBoat; spell < kNumSpells;
                 spell = SpellID(spell + 1)) {
                if (!prohibited[spell]
                    && akSpellTraits[spell].m_level == level) {
                    totalWeight -= akSpellTraits[spell].m_townGetsItChance[townType];
                    if (totalWeight <= 0)
                        break;
                }
            }
            townSpells[level - 1][slot] = spell;
            prohibited[spell] = true;
        }
    }

    for (level = MAGE_GUILD_LEVELS; level > 0; --level) {
        if (HasBuilding(level - 1, false))
            break;
    }
    mageLevel = static_cast<signed char>(level);
    set_spells_available();
}

DC_ADDRESS(0x166b64, 0xa4)
MAC_ADDRESS(0x1b3d54, 0xe8)
DC_LOC(1206, 14)
void town::set_spells_available()
{
    int count;
    memset(maxTownSpellAvailable, 0, sizeof(maxTownSpellAvailable));
    for (int level = 1; level <= mageLevel; level++) {
        count = gSpellLimits[level - 1];
        if (townType == eTownTower && HasBuilding(LIBRARY_ID, true))
            count++;
        while (count > 0
               && townSpells[level - 1][count - 1] == eSpellNone)
            count--;
        maxTownSpellAvailable[level - 1] = count;
    }
}

// A horde building may be upgraded automatically. Population changes
// still depend on the requested building.
VA(0x005be930, 0x330)
DC_ADDRESS(0x166c08, 0x2ce)
MAC_ADDRESS(0x1b3e3c, 0x3a0)
DC_LOC(1226, 81)
type_building_id town::create_building(type_building_id building)
{
    int slot;
    short dwelling;
    type_building_id built = building;
    populationMask |= bitNumber[building];
    populationMask &= ~included_buildings[townType][building];

    for (slot = 0; slot < TOWN_HORDE_SLOTS; slot++) {
        dwelling = const_horde_effects[townType][slot].dwelling;
        if (building == g_hordeBuildings[slot]) {
            populationMask &= ~bitNumber[DWELLING_0_ID + dwelling];
            if (dwelling < kNumCreatureTypesPerTown
                && HasBuilding(DWELLING_0_UPG_ID + dwelling, false)) {
                populationMask &= ~bitNumber[building];
                populationMask &= ~bitNumber[DWELLING_0_UPG_ID + dwelling];
                built = g_hordeBuildings[slot + 1];
                populationMask |= bitNumber[built];
            }
        }
        if (HasBuilding(g_hordeBuildings[slot], false)) {
            if (building == DWELLING_0_UPG_ID + dwelling) {
                populationMask &= ~bitNumber[building];
                populationMask &= ~bitNumber[g_hordeBuildings[slot]];
                built = g_hordeBuildings[slot + 1];
                populationMask |= bitNumber[built];
            }
        }
    }

    if (building >= DWELLING_0_ID && building <= DWELLING_6_ID) {
        short tier = building - DWELLING_0_ID;
        TCreatureType creature = gDwellingType[townType][tier];
        population[tier] = akCreatureTypeTraits[creature].growthRate;
    }
    if (building >= DWELLING_0_UPG_ID && building <= DWELLING_6_UPG_ID) {
        short upgraded = building - DWELLING_0_ID;
        short tier = building - DWELLING_0_UPG_ID;
        population[upgraded] = population[tier];
        population[tier] = 0;
    }

    if (townType == eTownRampart || townType == eTownNecropolis
        || townType == eTownConflux) {
        switch (building) {
        case HALL_VILLAGE_ID:
            create_building(EXTRA_2_ID);
            break;
        case HALL_TOWN_ID:
            create_building(EXTRA_3_ID);
            break;
        case HALL_CITY_ID:
            create_building(EXTRA_4_ID);
            break;
        case HALL_CAPITOL_ID:
            create_building(EXTRA_5_ID);
            break;
        }
    }
    return built;
}

VA(0x005bec60, 0x173)
DC_ADDRESS(0x166ed8, 0xf0)
MAC_ADDRESS(0x1b41dc, 0x1c8)
DC_LOC(1313, 19)
void town::destroy_extra_capitol()
{
    if (!IsCapitol() || playerOwner < 0)
        return;
    playerData* player = &gpGame->player[playerOwner];

    for (int slot = 0; slot < player->numTowns; ++slot) {
        if (player->towns[slot] != id
            && gpGame->GetTown(player->towns[slot])->IsCapitol()) {
            populationMask &= ~bitNumber[HALL_CAPITOL_ID];
            populationMask |= bitNumber[HALL_CITY_ID];
            full_building_mask &= ~bitNumber[HALL_CAPITOL_ID];

            NewmapCell* cell = gpGame->worldMap.cell(mapX, mapY, mapZ);
            gpGame->ConvertObject(cell);
            break;
        }
    }
}

VA(0x005bede0, 0x427)
DC_ADDRESS(0x166fc8, 0x202)
MAC_ADDRESS(0x1b43ac, 0x420)
OD_ADDRESS(0x6d0fb0, 0x2a5)
DC_LOC(1340, 70)
type_building_id town::BuildBuilding(int buildingId,
                                     bool SetBuiltFlag,
                                     bool apply_special_effect)
{
    bool hadFort = IsCastle();
    bool hadCapitol = IsCapitol();
    type_building_id built = create_building(type_building_id(buildingId));

    // Below Hard, a town on an all-computer team must skip a day
    // between buildings. game::PerDay counts builtThisTurn down from 2
    // in that case and clears it overnight for everyone else.
    if (SetBuiltFlag && buildingId != DOCK_WITH_BOAT_ID) {
        if (gpGame->sSetup.difficulty >= GAME_DIFFICULTY_HARD
            || gpGame->is_human_ally(playerOwner))
            builtThisTurn = 1;
        else
            builtThisTurn = 2;
    }

    update_full_building_mask();

    if (buildingId <= MAGE_GUILD5_ID) {
        mageLevel = buildingId + 1;
        set_spells_available();
    }
    if (townType == eTownTower && buildingId == LIBRARY_ID)
        set_spells_available();
    GiveSpells(NULL);

    if ((IsCapitol() && !hadCapitol)
        || (IsCastle() && !hadFort))
    {
        NewmapCell* cell = gpGame->worldMap.cell(mapX, mapY, mapZ);
        // Retail bug: the new look is neither recorded nor sent. A replay
        // shows the finished fort or capitol from the start. Waiting
        // network players see the old town until the next saved game
        // arrives.
        gpGame->ConvertObject(cell);
    }
    if (gpGame->sMapHeader.m_victoryCondition.CheckForUpgradedTown()) {
        CheckEndGame(END_GAME_FORCE_NONE);
    }

    if (townType == eTownTower) {
        if (buildingId == WATCHTOWER_ID)
            gpGame->SetVisibility(mapX, mapY, mapZ, playerOwner,
                                  WATCHTOWER_VISIBILITY_RADIUS, false);
        if (buildingId == HOLY_GRAIL_ID) {
            gpGame->SetVisibility(MAP_WIDTH / 2, MAP_HEIGHT / 2, 0, playerOwner,
                                  MAP_WIDTH, false);
            if (gpGame->GetNumMapLevels() > 1)
                gpGame->SetVisibility(MAP_WIDTH / 2, MAP_HEIGHT / 2, 1,
                                      playerOwner, MAP_WIDTH, false);
        }
    }

    hero* pHero;
    if (garrisonHero != eHeroNone && apply_special_effect) {
        pHero = gpGame->GetHero(garrisonHero);
        ApplySpecialBuildingEffect(pHero);
    }
    if (occupyingHero != eHeroNone && apply_special_effect) {
        pHero = gpGame->GetHero(occupyingHero);
        ApplySpecialBuildingEffect(pHero);
    }
    return built;
}

VA(0x005bf210, 0x1A5)
DC_ADDRESS(0x1671cc, 0xa6)
MAC_ADDRESS(0x1b47cc, 0x17c)
OD_ADDRESS(0x6d1300, 0xfe)
DC_LOC(1417, 20)
void town::update_shipyard()
{
    if (!HasBuilding(DOCK_ID, true))
        return;
    type_point point(boatX, boatY, mapZ);

    NewmapCell* cell = gpGame->get_cell(point);
    if (!cell->is_trigger
        || (cell->type != BOAT && cell->type != HERO)) {
        if (!HasBuilding(DOCK_WITH_BOAT_ID, false))
            return;
        populationMask &= ~bitNumber[DOCK_WITH_BOAT_ID];
        update_full_building_mask();
    } else if (!(HasBuilding(DOCK_WITH_BOAT_ID, true))) {
        create_building(DOCK_WITH_BOAT_ID);
        return;
    }
}

VA(0x005bf3c0, 0x11E)
DC_ADDRESS(0x167274, 0x102)
MAC_ADDRESS(0x1b4948, 0x224)
DC_LOC(1442, 20)
bool town::buy_building(type_building_id building)
{
    if (playerOwner < 0)
        return false;
    if (!can_build(building))
        return false;
    int* costs = get_build_cost_array(building);
    int resource;
    playerData* player = &gpGame->player[playerOwner];
    if (!player->IsHuman()) {
        AI_trade_resources(playerOwner, costs, 1);
        if (builtThisTurn)
            return false;
    }
    for (resource = 0; resource < NUM_RESOURCES; resource++) {
        if (player->resources[resource] < costs[resource])
            return false;
    }
    for (resource = 0; resource < NUM_RESOURCES; resource++)
        player->resources[resource] -= costs[resource];
    BuildBuilding(building, true, true);
    return true;
}

VA(0x005bf4e0, 0xC)
DC_ADDRESS(0x167378, 0xe)
MAC_ADDRESS(0x1b4b6c, 0x14)
OD_ADDRESS(0x6d15c0, 0x26)
DC_LOC(1466, 2)
bool town::CanBuildDock() const
{
    return boatX != TOWN_DOCK_SITE_NONE;
}

// Dead in retail (never read; SoD 3.1 /Od 0x6d15f0, unconfirmed in Complete):
// The compiler substitutes 10 directly for the local constant.
VA(0x005bf4f0, 0x7A)
DC_ADDRESS(0x167388, 0x52)
MAC_ADDRESS(0x1b4b80, 0xa0)
OD_ADDRESS(0x6d15f0, 0x83)
DC_LOC(1473, 24)
void town::CalcNumLevelArchers(int* numArchers, int* archerLevel)
{
    const int kArcherLevel = 10;
    *archerLevel = kArcherLevel;
    int archerCount = 4;
    for (int building = 0; building < MAX_BUILDING_TYPE; building++) {
        if (is_legal_building(type_building_id(building))
                && HasBuilding(building, false))
            archerCount++;
    }
    *numArchers = archerCount;
}

VA(0x005bf570, 0x86)
DC_ADDRESS(0x1673dc, 0x7c)
MAC_ADDRESS(0x1b4c20, 0x8c)
DC_LOC(1502, 5)
long town::get_castle_growth_bonus(TCreatureType creature) const
{
    if (HasBuilding(CASTLE_CASTLE_ID, false))
        return akCreatureTypeTraits[creature].growthRate;
    if (HasBuilding(CASTLE_CITADEL_ID, false))
        return akCreatureTypeTraits[creature].growthRate / 2;
    return 0;
}

VA(0x005bf600, 0xC6)
DC_ADDRESS(0x167458, 0x7c)
MAC_ADDRESS(0x1b4cac, 0x130)
OD_ADDRESS(0x6d1730, 0xcc)
DC_LOC(1514, 18)
short town::get_gold_income(bool include_silo) const
{
    short income = 500;
    if (HasBuilding(HALL_TOWN_ID, false))
        income = 1000;
    if (HasBuilding(HALL_CITY_ID, false))
        income = 2000;
    if (HasBuilding(HALL_CAPITOL_ID, false))
        income = 4000;
    if (include_silo && HasBuilding(MARKETPLACE_SILO_ID, false)) {
        int* siloIncome = get_silo_income();
        income += siloIncome[GOLD];
    }
    if (HasBuilding(HOLY_GRAIL_ID, true))
        income += 5000;
    return income;
}

VA(0x005bf6d0, 0x97)
DC_ADDRESS(0x1674d4, 0x70)
MAC_ADDRESS(0x1b4ddc, 0x14c)
OD_ADDRESS(0x6d1830, 0x99)
DC_LOC(1538, 15)
type_building_id town::get_horde(long dwelling) const
{
    if (!HasBuilding(DWELLING_0_ID + dwelling, true))
        return MAX_BUILDING_TYPE;
    for (int slot = 0; slot < TOWN_HORDE_SLOTS; slot++) {
        if (HasBuilding(g_hordeBuildings[slot], true)) {
            if (const_horde_effects[townType][slot].dwelling == dwelling)
                return g_hordeBuildings[slot];
        }
    }
    return MAX_BUILDING_TYPE;
}

VA(0x005bf770, 0x9E)
DC_ADDRESS(0x167544, 0x8e)
MAC_ADDRESS(0x1b4f28, 0x138)
OD_ADDRESS(0x6d18f0, 0xa7)
DC_LOC(1559, 16)
long town::get_horde_bonus(long dwelling) const
{
    if (!HasBuilding(DWELLING_0_ID + dwelling, true))
        return 0;
    long bonus = 0;
    for (int slot = 0; slot < TOWN_HORDE_SLOTS; slot++) {
        if (HasBuilding(g_hordeBuildings[slot], true)) {
            if (const_horde_effects[townType][slot].dwelling == dwelling)
                bonus = const_horde_effects[townType][slot].bonus;
        }
    }
    return bonus;
}

VA(0x005bf810, 0xE2)
MAC_ADDRESS(0x1b5060, 0xc0)
long town::get_statue_of_legion_bonus(long dwelling) const
{
    long bonus = 0;
    if (playerOwner >= 0 && gpGame->player[playerOwner].hasGivenArtifact(eArtifactStatueOfLegion)) {
        long growth;
        TCreatureType creature = gDwellingType[townType][dwelling];
        growth = akCreatureTypeTraits[creature].growthRate;
        growth += get_castle_growth_bonus(creature);
        bonus = growth / 2;
    }
    return bonus;
}

// Only equipped Legion pieces count. A visiting hero may already be
// on the town's map cell before occupyingHero is set.
VA(0x005bf900, 0x258)
DC_ADDRESS(0x1675d4, 0x172)
MAC_ADDRESS(0x1b5120, 0x2f4)
DC_LOC(1581, 52)
long town::get_legion_bonus(long dwelling) const
{
    long level = dwelling % kNumCreatureTypesPerTown + 1;
    hero* visitingHero = NULL;
    hero* pGarrisonHero = NULL;
    int bonus = 0;

    if (garrisonHero >= 0)
        pGarrisonHero = gpGame->GetHero(garrisonHero);

    if (occupyingHero >= 0) {
        visitingHero = gpGame->GetHero(occupyingHero);
    } else {
        NewmapCell* cell = gpGame->get_cell(get_location());
        if (cell->type == HERO)
            visitingHero = gpGame->GetHero(cell->extraInfo);
    }

    switch (level) {
    case TOWN_DWELLING_TIER_2:
        if (visitingHero)
            bonus += visitingHero->IsWieldingArtifact(eArtifactLegsOfLegion) * 5;
        if (pGarrisonHero)
            bonus += pGarrisonHero->IsWieldingArtifact(eArtifactLegsOfLegion) * 5;
        break;
    case TOWN_DWELLING_TIER_3:
        if (visitingHero)
            bonus += visitingHero->IsWieldingArtifact(eArtifactHipsOfLegion) * 4;
        if (pGarrisonHero)
            bonus += pGarrisonHero->IsWieldingArtifact(eArtifactHipsOfLegion) * 4;
        break;
    case TOWN_DWELLING_TIER_4:
        if (visitingHero)
            bonus += visitingHero->IsWieldingArtifact(eArtifactTorsoOfLegion) * 3;
        if (pGarrisonHero)
            bonus += pGarrisonHero->IsWieldingArtifact(eArtifactTorsoOfLegion) * 3;
        break;
    case TOWN_DWELLING_TIER_5:
        if (visitingHero)
            bonus += visitingHero->IsWieldingArtifact(eArtifactArmsOfLegion) * 2;
        if (pGarrisonHero)
            bonus += pGarrisonHero->IsWieldingArtifact(eArtifactArmsOfLegion) * 2;
        break;
    case TOWN_DWELLING_TIER_6:
        if (visitingHero)
            bonus += visitingHero->IsWieldingArtifact(eArtifactHeadOfLegion);
        if (pGarrisonHero)
            bonus += pGarrisonHero->IsWieldingArtifact(eArtifactHeadOfLegion);
        break;
    }
    return bonus;
}

// Compute growth for the highest dwelling built at this tier. The
// Grail's bonus includes all other growth bonuses.
VA(0x005bfb60, 0x266)
DC_ADDRESS(0x167748, 0xfe)
MAC_ADDRESS(0x1b5414, 0x1fc)
DC_LOC(1639, 36)
short town::get_growth_rate(short dwelling) const
{
    short slot;
    short growth = 0;
    if (!HasBuilding(DWELLING_0_ID + dwelling, true))
        return 0;
    if (dwelling < kNumCreatureTypesPerTown
        && HasBuilding(DWELLING_0_UPG_ID + dwelling, true))
        return 0;

    TCreatureType creature = gDwellingType[townType][dwelling];
    growth += akCreatureTypeTraits[creature].growthRate;
    growth += get_castle_growth_bonus(creature);

    if (playerOwner >= 0) {
        growth += get_statue_of_legion_bonus(dwelling);
        growth += get_legion_bonus(dwelling);
    }

    for (slot = 0; slot < TOWN_HORDE_SLOTS; slot++) {
        if (HasBuilding(g_hordeBuildings[slot], true)
            && const_horde_effects[townType][slot].dwelling == dwelling) {
            growth += const_horde_effects[townType][slot].bonus;
            break;
        }
    }

    growth += generator_bonus[dwelling];
    if (HasBuilding(HOLY_GRAIL_ID, true))
        growth += growth / 2;
    return growth;
}

VA(0x005bfdd0, 0x74)
DC_ADDRESS(0x167848, 0xb6)
MAC_ADDRESS(0x1b5610, 0xc8)
OD_ADDRESS(0x6d1f70, 0xbd)
DC_LOC(1682, 23)
void town::increase_population(TCreatureType bonus_creature,
                               TCreatureType alternate_bonus, long bonus_amount)
{
    for (short dwelling = 0; dwelling < TOWN_DWELLING_SLOTS; dwelling++) {
        short growth = get_growth_rate(dwelling);
        if (growth > 0) {
            TCreatureType creature =
                gDwellingType[townType][dwelling];
            if (creature == bonus_creature || creature == alternate_bonus)
                growth += bonus_amount;
            if (playerOwner == NO_PLAYER)
                growth = growth / 2;
            population[dwelling] += growth;
        }
    }
}

VA(0x005bfe50, 0x55)
DC_ADDRESS(0x167900, 0x56)
MAC_ADDRESS(0x1b56d8, 0x100)
OD_ADDRESS(0x6d2060, 0x92)
DC_LOC(1711, 15)
void town::change_generator_bonus(TCreatureType creature, long change)
{
    int slot;
    for (slot = 0; slot < TOWN_DWELLING_SLOTS; slot++) {
        if (gDwellingType[townType][slot]
            == creature)
            break;
    }
    if (slot == TOWN_DWELLING_SLOTS)
        return;
    generator_bonus[slot] += change;
    if (slot < kNumCreatureTypesPerTown)
        generator_bonus[slot + kNumCreatureTypesPerTown] += change;
}

static void show_building_rewards(const town* this_town,
                           std::vector<type_dialog_resource>& rewards);
static void show_creature_rewards(const town* this_town,
                           std::vector<type_dialog_resource>& rewards);

VA(0x005c0220, 0x1DA)
DC_ADDRESS(0x167958, 0x132)
MAC_ADDRESS(0x1b57d8, 0x198)
OD_ADDRESS(0x6d2630, 0x179)
DC_LOC(1732, 22)
static void show_building_rewards(const town* this_town,
                           std::vector<type_dialog_resource>& rewards)
{
    int i;
    std::string msg;
    for (i = 0; i < rewards.size(); i++) {
        if (i > 0) {
            if (i == rewards.size() - 1)
                msg += (*GameText)[GENERAL_TEXT_LIST_AND];
            else
                msg += ", ";
        }
        msg += GetBuildingName(this_town->townType, rewards[i].qualifier);
    }
    msg = format_string((*GameText)[GENERAL_TEXT_EVENT_BUILDINGS_FORMAT],
                         this_town->cName.c_str(), msg.c_str());
    if (gpCurPlayer->IsLocalHuman()
        && giCurPlayer == this_town->playerOwner)
        extended_dialog(msg.c_str(), rewards);
    rewards.clear();
}

// The message format supplies the first count. Include the others
// immediately before the corresponding creature names.
VA(0x005c0400, 0x26F)
DC_ADDRESS(0x167a8c, 0x1b0)
MAC_ADDRESS(0x1b5970, 0x220)
DC_LOC(1760, 27)
static void show_creature_rewards(const town* this_town,
                           std::vector<type_dialog_resource>& rewards)
{
    int i;
    long count;
    std::string msg;
    int creature;
    for (i = 0; i < rewards.size(); i++) {
        count = HIWORD(rewards[i].qualifier);
        creature = LOWORD(rewards[i].qualifier);
        if (i > 0) {
            if (i == rewards.size() - 1)
                msg += (*GameText)[GENERAL_TEXT_LIST_AND];
            else
                msg += ", ";
            msg += format_string("%d ", count);
        }
        msg += GetArmyName(creature, count);
    }
    count = HIWORD(rewards[0].qualifier);
    msg = format_string((*GameText)[GENERAL_TEXT_EVENT_CREATURES_FORMAT],
                         count, msg.c_str(), this_town->cName.c_str());
    if (gpCurPlayer->IsLocalHuman()
        && giCurPlayer == this_town->playerOwner)
        extended_dialog(msg.c_str(), rewards);
    rewards.clear();
}

// Retail bug: The event loop tests 44 bits, but each row of building
// IDs has only 41 entries. Bits 41 through 43 index past the row.
VA(0x005bfeb0, 0x369)
DC_ADDRESS(0x167c3c, 0x32c)
MAC_ADDRESS(0x1b5b90, 0x3f4)
DC_LOC(1793, 88)
void town::give_event_reward(const TTownEvent& thisEvent)
{
    int i;
    __int64 reward_mask = 0;
    __int64 exclude_mask = get_building_mask();
    // Retail bug: The event row has 41 slots. Set padding bits 41
    // through 43 index beyond the row before translation to building IDs.
    for (i = 0; i < MAX_BUILDING_TYPE; i++) {
        if (thisEvent.BuildBuildings & bitNumber[i])
            reward_mask |= bitNumber[g_eventBuildingIds[townType][i]];
    }
    for (i = 0; i < MAX_BUILDING_TYPE; i++) {
        if (gTownEligibleBuildMask[townType] & bitNumber[i]) {
            if (reward_mask & bitNumber[i])
                exclude_mask |= included_buildings[townType][i];
        } else {
            exclude_mask |= bitNumber[i];
        }
    }
    if (boatX == TOWN_DOCK_SITE_NONE)
        exclude_mask |= bitNumber[DOCK_ID];
    reward_mask &= ~exclude_mask;

    std::vector<type_dialog_resource> rewards;
    type_dialog_resource reward;
    for (i = 0; i < MAX_BUILDING_TYPE; i++) {
        if (reward_mask & bitNumber[i]) {
            BuildBuilding(i, false, true);
            reward.resource = EGameResource(townType + RES_BUILDING_TT_0);
            reward.qualifier = i;
            rewards.push_back(reward);
            if (rewards.size() == TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT)
                show_building_rewards(this, rewards);
        }
    }
    if (rewards.size() > 0)
        show_building_rewards(this, rewards);

    for (i = 0; i < kNumCreatureTypesPerTown; i++) {
        if (thisEvent.generatorBonuses[i] != 0) {
            if (HasBuilding(DWELLING_0_UPG_ID + i, true)) {
                population[i + kNumCreatureTypesPerTown] +=
                    thisEvent.generatorBonuses[i];
                reward.resource = RES_MONSTER;
                reward.qualifier = MAKELONG(
                    gDwellingType[townType][i + kNumCreatureTypesPerTown],
                    thisEvent.generatorBonuses[i]);
                rewards.push_back(reward);
            } else if (HasBuilding(DWELLING_0_ID + i, true)) {
                population[i] += thisEvent.generatorBonuses[i];
                reward.resource = RES_MONSTER;
                reward.qualifier = MAKELONG(gDwellingType[townType][i],
                                            thisEvent.generatorBonuses[i]);
                rewards.push_back(reward);
            }
        }
        if (rewards.size() == TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT)
            show_creature_rewards(this, rewards);
    }
    if (rewards.size() > 0)
        show_creature_rewards(this, rewards);
}

// Dead in retail (never read; SoD 3.1 /Od 0x6d3140, unconfirmed in Complete):
// The water test reads GroundSet again after copying it to terrain.
VA(0x005c0c90, 0x89)
DC_ADDRESS(0x167f68, 0x8a)
MAC_ADDRESS(0x1b5f84, 0xc8)
OD_ADDRESS(0x6d3140, 0xd9)
DC_LOC(1889, 19)
static bool check_shipyard_square(town* current_town, long x, long y)
{
    if (x < 0 || x >= MAP_WIDTH || y < 0 || y >= MAP_HEIGHT)
        return false;

    NewmapCell* cell = gpGame->worldMap.cell(x, y, current_town->mapZ);
    TTerrainType terrain = static_cast<TTerrainType>(cell->GroundSet);
    if (cell->GroundSet != eTerrainWater)
        return false;
    if (cell->IsBlocked)
        return false;
    if (cell->is_trigger && cell->type != BOAT)
        return false;
    current_town->boatX = static_cast<unsigned char>(x);
    current_town->boatY = static_cast<unsigned char>(y);
    return true;
}

VA(0x005c08c0, 0x3CE)
DC_ADDRESS(0x167ff4, 0x33c)
MAC_ADDRESS(0x1b604c, 0x440)
DC_LOC(1914, 98)
static void initialize_buildings(town* current_town, const TownExtra* town_setup)
{
    int i;
    int j;
    memset(current_town->population, 0, sizeof(current_town->population));
    current_town->set_mask(0);
    current_town->create_building(HALL_VILLAGE_ID);

    __int64 disabled_buildings = 0;
    if (gpGame->sMapHeader.m_victoryCondition.Type
            == eVCBuildHolyGrailStruct
        && !gpGame->sMapHeader.m_victoryCondition.IsGrailTarget(current_town))
        disabled_buildings |= bitNumber[HOLY_GRAIL_ID];

    current_town->boatX = town::TOWN_DOCK_SITE_NONE;
    current_town->boatY = town::TOWN_DOCK_SITE_NONE;
    // Check the two possible berths in order. The first usable one
    // becomes the launch tile for every boat the town builds.
    //
    //       . @ .    @ = town entrance
    //       . . .
    //       1 . 2
    if (!(gTownEligibleBuildMask[current_town->townType] & bitNumber[DOCK_ID])
        || (!check_shipyard_square(current_town, current_town->mapX - 1,
                                   current_town->mapY + 2)
            && !check_shipyard_square(current_town, current_town->mapX + 1,
                                      current_town->mapY + 2)))
        disabled_buildings |= bitNumber[DOCK_ID];

    if (town_setup->bCustomBuildings) {
        // Convert the editor's 41 building slots to the game's 44 IDs.
        for (i = 0; i < TOWN_EVENT_BUILDING_SLOTS; i++) {
            if (town_setup->BuildingDisabledMask & bitNumber[i]) {
                j = g_eventBuildingIds[current_town->townType][i];
                disabled_buildings |= bitNumber[j];
            }
        }
        if (disabled_buildings & bitNumber[HORDE_ID])
            disabled_buildings |= bitNumber[HORDE_UPG_ID];
        if (disabled_buildings & bitNumber[HORDE_2_ID])
            disabled_buildings |= bitNumber[HORDE_2_UPG_ID];
        current_town->set_legal_buildings(disabled_buildings);

        __int64 built_mask = 0;
        for (i = 0; i < TOWN_EVENT_BUILDING_SLOTS; i++) {
            if (town_setup->BuildingBuiltMask & bitNumber[i]) {
                j = g_eventBuildingIds[current_town->townType][i];
                built_mask |= bitNumber[j];
                // Retail bug: An unused slot maps to MAX_BUILDING_TYPE,
                // one entry past the end of the inclusion table's row.
                built_mask |= town::included_buildings[current_town->townType][j];
            }
        }
        for (j = 0; j < MAX_BUILDING_TYPE; j++) {
            if ((built_mask & bitNumber[j])
                && !current_town->is_legal_building(type_building_id(j)))
                built_mask &= ~bitNumber[j];
        }
        for (j = 0; j < MAX_BUILDING_TYPE; j++) {
            if (built_mask & bitNumber[j])
                current_town->create_building(type_building_id(j));
        }
        return;
    }

    current_town->set_legal_buildings(disabled_buildings);
    if (town_setup->HasFort)
        current_town->create_building(CASTLE_FORT_ID);
    if (current_town->playerOwner >= 0) {
        current_town->create_building(TAVERN_ID);
        if (current_town->HasBuilding(CASTLE_FORT_ID, false)) {
            current_town->create_building(DWELLING_0_ID);
            if (Random(1, 100) <= 30)
                current_town->create_building(DWELLING_1_ID);
        }
    } else {
        current_town->create_building(DWELLING_0_ID);
        current_town->create_building(DWELLING_1_ID);
    }
}

// A custom army can specify a random creature tier. Negative IDs encode
// the tier and whether to use its upgrade.
DC_ADDRESS(0x168330, 0xfc)
MAC_ADDRESS(0x1b648c, 0x1ac)
DC_LOC(2017, 40)
static void initialize_army(town* current_town, const TownExtra* town_setup)
{
    int slot;
    TCreatureType troop;
    int tier;

    const int neutralTiers = 4;
    DATA(0x00688e84) static long probability[neutralTiers] = { 33, 33, 20, 13 };

    DATA(0x00688e94) static long quantity_low[neutralTiers] = { 8, 5, 3, 1 };

    DATA(0x00688ea4) static long quantity_high[neutralTiers] = { 15, 7, 5, 3 };

    if (town_setup->bCustomArmies) {
        for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
            current_town->get_army().numTroops[slot] =
                town_setup->townArmy.numTroops[slot];
            if (current_town->get_army().numTroops[slot] > 0) {
                troop = town_setup->townArmy.armies[slot];
                if (troop <= randomBaseCreatureLevel1) {
                    tier = (randomBaseCreatureLevel1 - troop) / 2;
                    if (troop & 1)
                        tier += kNumCreatureTypesPerTown;
                    troop = gDwellingType[current_town->townType][tier];
                }
                current_town->get_army().armies[slot] = troop;
            } else {
                current_town->get_army().armies[slot] = eCreatureNone;
            }
        }
    } else {
        for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
            current_town->get_army().armies[slot] = eCreatureNone;
            current_town->get_army().numTroops[slot] = 0;
        }
        if (current_town->playerOwner >= 0)
            return;
        for (slot = 0; slot < neutralTiers; slot++) {
            if (Random(1, 100) <= probability[slot]) {
                troop = gDwellingType[current_town->townType][slot];
                current_town->get_army().Add(troop,
                    Random(quantity_low[slot], quantity_high[slot]));
            }
        }
    }
}

DATA(0x00688eb4) int g_siloIncome[kNumTownTypes][NUM_RESOURCES] = {
    { 1, 0, 1, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 1, 0, 0 },
    { 0, 0, 0, 0, 0, 1, 0 },
    { 0, 1, 0, 0, 0, 0, 0 },
    { 1, 0, 1, 0, 0, 0, 0 },
    { 0, 0, 0, 1, 0, 0, 0 },
    { 1, 0, 1, 0, 0, 0, 0 },
    { 1, 0, 1, 0, 0, 0, 0 },
    { 0, 1, 0, 0, 0, 0, 0 }
};

VA(0x005c0670, 0x24E)
DC_ADDRESS(0x16842c, 0x66)
MAC_ADDRESS(0x1b6638, 0xbc)
OD_ADDRESS(0x6d2aa0, 0xaf)
DC_LOC(2063, 15)
void town::initialize(const TownExtra* town_setup)
{
    townType = town_setup->townType;
    playerOwner = NO_PLAYER;
    memset(generator_bonus, 0, sizeof(generator_bonus));
    gpGame->ClaimTown(id, town_setup->playerOwner, false, false);
    initialize_army(this, town_setup);
    initialize_buildings(this, town_setup);
    update_full_building_mask();
    SpellDisabledMask = town_setup->SpellDisabledMask;
    initialize_spells(town_setup);
}

// Include the lower buildings replaced by upgrades.
DC_ADDRESS(0x168494, 0x6e)
MAC_ADDRESS(0x1b66f4, 0x104)
DC_LOC(2084, 8)
void town::update_full_building_mask()
{
    full_building_mask = populationMask;
    for (int i = 0; i < MAX_BUILDING_TYPE; i++)
        if (HasBuilding(i, false))
            full_building_mask |= included_buildings[townType][i];
}

VA(0x005c0d20, 0x13D)
DC_ADDRESS(0x168504, 0x158)
MAC_ADDRESS(0x1b67f8, 0x19c)
DC_LOC(2097, 34)
bool town::can_build(short building_id) const
{
    if (gpGame->TownAlreadyBuiltOn(id))
        return false;
    if (!is_legal_building(type_building_id(building_id)))
        return false;
    if (building_id == DOCK_ID)
        return CanBuildDock();
    if (building_id == HALL_CAPITOL_ID)
        return !gpGame->player[playerOwner].HasCapitol();
    __int64 requirements = gHierarchyMask[townType][building_id];
    __int64 building_mask = get_building_mask();
    if (gpGame->is_tutorial && building_id == DWELLING_2_ID
        && townType == eTownCastle)
        requirements &= ~bitNumber[BLACKSMITH_ID];
    if (building_mask & bitNumber[building_id])
        return false;
    if ((requirements & building_mask) == requirements)
        return true;
    return false;
}

// Check whether the town can meet the prerequisites eventually, counting
// both the buildings it has and those it may build.
VA(0x005c0e60, 0xC0)
DC_ADDRESS(0x16865c, 0xb6)
MAC_ADDRESS(0x1b6994, 0xf8)
OD_ADDRESS(0x6d3710, 0xdd)
DC_LOC(2139, 21)
bool town::can_ever_build(type_building_id building_id) const
{
    if (!is_legal_building(building_id))
        return false;
    if (building_id == DOCK_ID)
        return CanBuildDock();
    if (building_id == HALL_CAPITOL_ID
        && gpGame->player[playerOwner].HasCapitol())
        return false;
    __int64 requirements = gHierarchyMask[townType][building_id];
    if ((requirements & (legal_buildings | full_building_mask))
        == requirements)
        return true;
    return false;
}

VA(0x005c0f20, 0x156)
DC_ADDRESS(0x168714, 0x18a)
MAC_ADDRESS(0x1b6a8c, 0x180)
OD_ADDRESS(0x6d3830, 0x1b5)
DC_LOC(2168, 25)
__int64 town::get_buildable_mask() const
{
    __int64 built_mask = get_building_mask();
    __int64 requirements;
    __int64 result = 0;
    for (int building = 0; building < MAX_BUILDING_TYPE; building++) {
        requirements = gHierarchyMask[townType][building];
        if (gpGame->is_tutorial && building == DWELLING_2_ID
            && townType == eTownCastle)
            requirements &= ~bitNumber[BLACKSMITH_ID];
        if (!(built_mask & bitNumber[building])
            && (built_mask & requirements) == requirements)
            result |= bitNumber[building];
    }
    result &= legal_buildings;
    if (!CanBuildDock())
        result &= ~bitNumber[DOCK_ID];
    if (gpGame->player[playerOwner].HasCapitol())
        result &= ~bitNumber[HALL_CAPITOL_ID];
    return result;
}

VA(0x005c1080, 0x64)
DC_ADDRESS(0x1688a0, 0x4e)
MAC_ADDRESS(0x1b6c0c, 0x68)
OD_ADDRESS(0x6d3a60, 0x6a)
DC_LOC(2199, 5)
int* town::get_build_cost_array(type_building_id building) const
{
    if (building < SPECIAL_BUILDING_ID)
        return NeutralBuildingCosts[building];
    if (building < DWELLING_0_ID)
        return SpecialBuildingCosts[townType][building - SPECIAL_BUILDING_ID];
    return DwellingCosts[townType][building - DWELLING_0_ID];
}

VA(0x005c10f0, 0x8A)
DC_ADDRESS(0x1688f0, 0x1e)
MAC_ADDRESS(0x1b6c74, 0x40)
OD_ADDRESS(0x6d3af0, 0x36)
DC_LOC(2212, 5)
void town::get_build_cost(type_building_id building, int resources[]) const
{
    const int* costs = get_build_cost_array(building);
    memcpy(resources, costs, NUM_RESOURCES * sizeof(int));
}

VA(0x005c1180, 0xA9)
DC_ADDRESS(0x168910, 0x5e)
MAC_ADDRESS(0x1b6cb4, 0xb4)
OD_ADDRESS(0x6d3b40, 0x98)
DC_LOC(2224, 16)
short town::get_build_cost(type_building_id building, EGameResource types[],
                         int amounts[]) const
{
    short resource;
    short count = 0;
    const int* costs = get_build_cost_array(building);
    memset(amounts, 0, NUM_RESOURCES * sizeof(int));
    for (resource = 0; resource < NUM_RESOURCES; resource++) {
        if (costs[resource] > 0) {
            types[count] = EGameResource(resource);
            amounts[count++] = costs[resource];
        }
    }
    return count;
}

VA(0x005c1230, 0x46)
DC_ADDRESS(0x168970, 0x6a)
MAC_ADDRESS(0x1b6d68, 0x60)
OD_ADDRESS(0x6d3c00, 0x68)
DC_LOC(2247, 8)
type_horde_effect* town::get_horde_effect(type_building_id building) const
{
    short slot;
    for (slot = 0; slot < TOWN_HORDE_SLOTS; slot++) {
        if (g_hordeBuildings[slot] == building)
            break;
    }
    if (slot >= TOWN_HORDE_SLOTS)
        return NULL;
    return &const_horde_effects[townType][slot];
}

VA(0x005c1280, 0x15)
DC_ADDRESS(0x1689dc, 0x10)
MAC_ADDRESS(0x1b6dc8, 0x18)
OD_ADDRESS(0x6d3c90, 0x22)
DC_LOC(2274, 2)
int* town::get_silo_income() const
{
    return g_siloIncome[townType];
}

VA(0x005c12a0, 0x39)
DC_ADDRESS(0x1689ec, 0x22)
MAC_ADDRESS(0x1b6de0, 0x40)
OD_ADDRESS(0x6d3cc0, 0x58)
DC_LOC(2283, 2)
bool town::is_legal_building(type_building_id building) const
{
    return (legal_buildings & bitNumber[building]) != 0;
}

DC_ADDRESS(0x168a10, 0x3e)
MAC_ADDRESS(0x1b6e20, 0x38)
DC_LOC(2291, 4)
void town::set_legal_buildings(__int64 disabled_buildings)
{
    legal_buildings = gTownEligibleBuildMask[townType] & ~disabled_buildings;
}

// Dead in retail (never called; SoD 3.1 /Od 0x6d3d90, unconfirmed in Complete):
// Tests whether the map disables a building normally available here.
DC_ADDRESS(0x168a50, 0x48)
DC_LOC(2300, 3)
bool town::is_disabled(type_building_id building) const
{
    if (is_legal_building(building))
        return false;
    return (gTownEligibleBuildMask[townType] & bitNumber[building]) != 0;
}

VA(0x005c12e0, 0xC9)
DC_ADDRESS(0x168a98, 0xbc)
MAC_ADDRESS(0x1b6e58, 0xc4)
OD_ADDRESS(0x6d3e30, 0xa9)
DC_LOC(2312, 28)
void town::hire(hero* new_hero, long player_id)
{
    playerData* player = &gpGame->player[player_id];
    THeroID heroId = new_hero->id;
    int recruitSlot;
    for (recruitSlot = 0; recruitSlot < playerData::TAVERN_RECRUIT_COUNT;
         recruitSlot++) {
        if (player->recruits[recruitSlot] == heroId)
            break;
    }

    player->resources[GOLD] -= gHeroGoldCost;
    PlaceInMap(heroId, player_id, true);
    GiveSpells(NULL);
    gpGame->replace_recruit(player_id, recruitSlot);
}

VA(0x005c13b0, 0x83)
DC_ADDRESS(0x168b54, 0x4c)
MAC_ADDRESS(0x1b6f1c, 0x88)
OD_ADDRESS(0x6d3f10, 0x46)
DC_LOC(2343, 5)
void town::PlaceInMap(THeroID hero_id, long player_id, bool reset_flags)
{
    hero* newHero = gpGame->GetHero(hero_id);
    newHero->PlaceInMap(player_id, get_location(), reset_flags);
}

VA(0x005c1440, 0xC)
DC_ADDRESS(0x168ba0, 0x16)
MAC_ADDRESS(0x1b6fa4, 0x1c)
DC_LOC(2356, 2)
TTerrainType town::GetNativeTerrain() const
{
    return townManager::GetNativeTerrain(townType);
}

VA(0x005c1450, 0xC)
DC_ADDRESS(0x168bb8, 0x16)
MAC_ADDRESS(0x1b6fc0, 0x1c)
DC_LOC(2367, 2)
const char* town::GetTypeName() const
{
    return townManager::GetTownTypeName(townType);
}

DC_ADDRESS(0x168bd0, 0x28)
MAC_ADDRESS(0x1b6fdc, 0x44)
DC_LOC(2375, 3)
armyGroup& town::get_army()
{
    if (garrisonHero < 0)
        return town_army;
    return gpGame->GetHero(garrisonHero)->heroArmy;
}

VA(0x005c1460, 0x38)
DC_ADDRESS(0x168bf8, 0x28)
MAC_ADDRESS(0x1b7020, 0x44)
OD_ADDRESS(0x6d4020, 0x3d)
DC_LOC(2385, 3)
const armyGroup& town::get_army() const
{
    if (garrisonHero < 0)
        return town_army;
    return gpGame->GetHero(garrisonHero)->heroArmy;
}

VA(0x005c14a0, 0x19)
DC_ADDRESS(0x168c20, 0x1c)
MAC_ADDRESS(0x1b7064, 0x28)
OD_ADDRESS(0x6d4070, 0x30)
DC_LOC(2397, 9)
type_building_id town::UpgradedDwellingID(type_building_id id)
{
    if (id == HORDE_ID)
        return HORDE_UPG_ID;
    if (id == HORDE_2_ID)
        return HORDE_2_UPG_ID;
    return type_building_id(id + kNumCreatureTypesPerTown);
}

static void InitializeBuildingCosts(int* costs,
                                    const std::vector<char*>& resource);

DATA(0x006a80f8)
int town::NeutralBuildingCosts[SPECIAL_BUILDING_ID][NUM_RESOURCES];
DATA(0x006a82dc)
int town::SpecialBuildingCosts[kNumTownTypes][TOWN_SPECIAL_BUILDING_COST_ROWS][NUM_RESOURCES];
DATA(0x006a9818)
int town::DwellingCosts[kNumTownTypes][TOWN_DWELLING_SLOTS][NUM_RESOURCES];

VA(0x005c14c0, 0x1F6)
DC_ADDRESS(0x168c3c, 0x112)
MAC_ADDRESS(0x1b708c, 0x158)
DC_LOC(2419, 53)
bool town::InitializeBuildingCostsTables()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x00688fb4, townBuildingSpreadsheetName, "building.txt"));
    int building;
    int type;
    if (!sheet)
        return false;

    int row = 0;
    row += 2;
    for (type = 0; type < kNumTownTypes; ++type) {
        row += 2;
        for (building = 0; building < TOWN_SPECIAL_BUILDING_COST_ROWS; ++building) {
            InitializeBuildingCosts(SpecialBuildingCosts[type][building],
                                    sheet->GetRow(row));
            ++row;
        }
    }

    row += 3;
    for (building = 0; building < SPECIAL_BUILDING_ID; ++building) {
        InitializeBuildingCosts(NeutralBuildingCosts[building], sheet->GetRow(row));
        ++row;
    }

    row += 2;
    for (type = 0; type < kNumTownTypes; ++type) {
        row += 2;
        for (building = 0; building < TOWN_DWELLING_SLOTS; ++building) {
            InitializeBuildingCosts(DwellingCosts[type][building],
                                    sheet->GetRow(row));
            ++row;
        }
    }

    ResourceManager::Dispose(sheet);
    return true;
}

DC_ADDRESS(0x168d50, 0xac)
MAC_ADDRESS(0x1b71e4, 0xa4)
DC_LOC(2476, 11)
static void InitializeBuildingCosts(int* costs,
                                    const std::vector<char*>& resource)
{
    costs[WOOD] = atoi(resource[WOOD]);
    costs[MERCURY] = atoi(resource[MERCURY]);
    costs[ORE] = atoi(resource[ORE]);
    costs[SULFUR] = atoi(resource[SULFUR]);
    costs[CRYSTAL] = atoi(resource[CRYSTAL]);
    costs[GEMS] = atoi(resource[GEMS]);
    costs[GOLD] = atoi(resource[GOLD]);
}

VA_COMPGEN(0x00506780, 0x60, BITSET_SET, Bitset48)
