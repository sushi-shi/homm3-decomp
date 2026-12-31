#include "era.h"
#include "era_hooks.h"
#include "era_town_looks.h"
#include "era_repairs.h"
#include "era_guild.h"
#include "era_enhancement.h"
#include "era_options.h"
#include "era_skills.h"

#include <algorithm>
#include <stdlib.h>
#include <string.h>

#include "town.h"

#include "owntext.h"

#include <limits.h>
#include "advmgr.h"
#include "adventuremapwindow.h"
#include "castle.h"
#include "creaturetype.h"
#include "cursor.h"
#include "exec.h"
#include "difficulty.h"
#include "game.h"
#include "hdoptions.h"
#include "netmsg.h"
#include "herospec.h"
#include "kb.h"
#include "kbwin.h"
#include "map_io.h"
#include "mapcell.h"
#include "mirroredmap.h"
#include "misc.h"
#include "philai.h"
#include "resourcemanager.h"
#include "terrain.h"
#include "textresource.h"
#include "townmgr.h"
#include "packed_words.h"
#include "overview.h"

// The weekly growth each horde building adds, in base and upgrade
// pairs; initialize_hordes fills in each upgrade entry and both dwelling
// slots. The bonuses are the Horde Growth column of CRTRAITS.TXT, whose
// 22 nonzero rows are exactly these creatures and their upgrades. The
// loader stores that column in horde_growth_rate, but nothing reads it:
// the game takes the bonus from this table.
type_horde_effect town::const_horde_effects[kNumTownTypes][TOWN_HORDE_SLOTS] = {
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
i32 g_eventBuildingIds[kNumTownTypes][TOWN_EVENT_BUILDING_SLOTS] = {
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
const type_building_id g_hordeBuildings[] = {
    HORDE_ID, HORDE_UPG_ID, HORDE_2_ID, HORDE_2_UPG_ID
};

i32 bEnteringTown = 0;

i64 town::included_buildings[kNumTownTypes][MAX_BUILDING_TYPE];

// Saves before version 25 use a fixed-size town name.
const i32 g_townNameFixedLength = 13;

i32 town::load(TAbstractFile* infile, i32 saveVersion)
{
    i32 spell;
    char char_buffer;
    u8 uchar_buffer;
    i32 count;
    i32 nameLength;
    u8 inBuf[kNumSpells];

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
        cName = std::string(gText);
    } else {
        infile->read(gText, g_townNameFixedLength);
        cName = std::string(gText);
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
i32 town::save(TAbstractFile* outfile)
{
    i32 spell;
    char char_buffer;
    u8 uchar_buffer;
    i32 count;
    u8 outBuf[kNumSpells];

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

    write_ushort(outfile, cName.original().length());
    outfile->write(cName.original().c_str(), cName.original().length());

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
        if (SpellDisabledMask[spell] || Era::guildBan(spell))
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

i32 town::GetPortraitFrame(bool is_small) const
{
    i32 frame;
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

void town::SetSummoningGenerator()
{
    i32 i;
    std::vector<i32> generators;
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

    i32 creatureCount = 0;
    for (i = 0; i < GENERATOR_CREATURE_SLOTS; ++i) {
        if (thisGenerator.type[i] != eCreatureNone)
            ++creatureCount;
    }

    if (creatureCount == 0)
        return;
    creatureCount = GameRand() % creatureCount;
    for (i = 0; i < GENERATOR_CREATURE_SLOTS; ++i) {
        if (thisGenerator.type[i] != eCreatureNone
            && creatureCount-- == 0)
            break;
    }
    summoningType = thisGenerator.type[i];
    summoningPopulation = akCreatureTypeTraits[summoningType].growthRate;
}

void town::ApplySpecialBuildingEffect(hero* townHero)
{
    // The HD edition gives the local player's heroes nothing while another
    // player has the turn: the town screen can be opened then, and the
    // bonus would change this machine's hero alone. It also holds back the
    // bonus of a building an allied computer player finishes round the
    // visiting hero, until the hero visits again in its own turn.
    if (gHDOptions.active
        && townHero->playerOwner == gpGame->GetLocalPlayerGamePos()
        && gpGame->GetLocalPlayer() != gpCurPlayer)
        return;
    if (townType == eTownDungeon && ManaVortexFull && HasBuilding(const_mana_vortex, false)) {
        i32 maxMana = Era::automaticVortexMana(*this, *townHero);
        if (townHero->mana < maxMana) {
            if (gpGame->IsLocalHuman(playerOwner))
                NormalDialog((*GameText)[GENERAL_TEXT_MANA_VORTEX_VISIT], // Mana Vortex
                             NORMAL_DIALOG_DEFAULT);
            townHero->mana = static_cast<i16>(maxMana);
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
        i32 experience = static_cast<i32>(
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
    for (i32 slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        town_army.armies[slot] = eCreatureNone;
    }
    builtThisTurn = 0;
    ManaVortexFull = true;
    summoningType = eCreatureNone;
    // A saved game holds these also for a town that has no use for them.
    summoningPopulation = 0;
    threatening_heroes = 0;
    bIsGrouped = 0;
    std::fill_n(&townSpells[0][0], sizeof(townSpells) / sizeof(townSpells[0][0]), eSpellNone);
}

void town::initialize_hordes()
{
    type_horde_effect* effect;
    type_horde_effect* upgrade;
    i16 typeIndex;
    i16 entry;
    i16 slot;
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

i32 town::HasGarrison()
{
    return occupyingHero >= 0 || get_army().HasCreatures() || Era::companyWorth(garrisonHero) > 0;
}

void town::GiveSpells(hero* forceHero) const
{
    if (!forceHero && occupyingHero == eHeroNone && garrisonHero == eHeroNone)
        return;

    hero* currentHero = NULL;
    for (i32 heroIndex = 0; heroIndex < 2 - (forceHero != NULL); heroIndex++) {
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
            for (i32 spell = 0; spell < kNumSpells; ++spell) {
                if (SpellDisabledMask[spell] || Era::guildBan(spell))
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
        for (i32 level = 0;
             level < currentHero->SSLevel[eSecSkillWisdom]
                         + MAX_SPELL_LEVEL_WITHOUT_WISDOM
                 && level <= mageLevel;
             ++level) {
            for (i32 slot = 0; slot < maxTownSpellAvailable[level]; ++slot)
                if (!Era::withheldScroll(*this,level,slot))
                    currentHero->AddSpell(townSpells[level][slot]);
        }
    }
    if (garrisonHero != eHeroNone) {
        if (!forceHero && occupyingHero != eHeroNone)
            forceHero = gpGame->GetHero(occupyingHero);
        Era::townLesson(gpGame->GetHero(garrisonHero), forceHero);
    }
}

void town::View(i32 bAlreadyFaded)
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

void town::Deallocate()
{
    playerData* player = &gpGame->player[playerOwner];
    i32 i;
    i32 slot = -1;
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

    // In a network game the local player can look at a town screen or
    // Kingdom Overview during another player's turn. In the HD edition a
    // town changing hands then closes both, since their town lists no
    // longer match. The original keeps the stale lists. An overview that
    // lost one of its own rows closes in every build: a click on the row
    // of a missing town or hero crashed. The town screen skips the entry of
    // a missing town instead.
    if (gbRemoteOn && gpGame->GetLocalPlayer() != gpCurPlayer) {
        if (gHDOptions.active)
            RequestTownScreenClose();
        if (gHDOptions.active || player == gpGame->GetLocalPlayer())
            RequestOverviewClose();
    }
}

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
void town::SwapHeroes()
{
    hero* pGarrisonHero = gpGame->GetHero(garrisonHero);
    hero* visitingHero = gpGame->GetHero(occupyingHero);
    i32 i;

    // A queued exchange can outlive the visiting hero. WoG cancels the
    // command before touching either hero or the player's roster.
    if (!visitingHero && Era::plugins())
        return;

    std::swap(garrisonHero, occupyingHero);

    i32 rosterIndex = gpCurPlayer->FindHero(visitingHero->id);
    gpGame->record_hide_hero(visitingHero, visitingHero->playerOwner, false);
    visitingHero->restore_cell();

    CMCHideHero change(visitingHero->id);
    SendMapChange(&change);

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
void town::initialize_spells(const TownExtra* townSetup)
{
    i32 level;
    i32 slot;
    i32 totalWeight;
    SpellID spell;
    std::bitset<kNumSpells> prohibited;
    for (spell = eSpellSummonBoat; spell < kNumSpells; spell = SpellID(spell + 1)) {
        prohibited[spell] =
            SpellDisabledMask[spell] || gpGame->m_spellDisabledInfo[spell] || Era::guildBan(spell);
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
    mageLevel = static_cast<i8>(level);
    set_spells_available();
}

void town::set_spells_available()
{
    i32 count;
    memset(maxTownSpellAvailable, 0, sizeof(maxTownSpellAvailable));
    for (i32 level = 1; level <= mageLevel; level++) {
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
type_building_id town::create_building(type_building_id building)
{
    i32 slot;
    i16 dwelling;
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
        i16 tier = building - DWELLING_0_ID;
        TCreatureType creature = gDwellingType[townType][tier];
        population[tier] = akCreatureTypeTraits[creature].growthRate;
    }
    if (building >= DWELLING_0_UPG_ID && building <= DWELLING_6_UPG_ID) {
        i16 upgraded = building - DWELLING_0_ID;
        i16 tier = building - DWELLING_0_UPG_ID;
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
        default:
            // Only hall upgrades create a matching extra building.
            break;
        }
    }
    return built;
}

void town::destroy_extra_capitol()
{
    if (Era::manyCapitols() || !IsCapitol() || playerOwner < 0)
        return;
    playerData* player = &gpGame->player[playerOwner];

    for (i32 slot = 0; slot < player->numTowns; ++slot) {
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

type_building_id town::BuildBuilding(i32 buildingId,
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
    if (apply_special_effect)
        Era::trainerBuilding(*this);

    update_full_building_mask();

    if (buildingId <= MAGE_GUILD5_ID) {
        mageLevel = buildingId + 1;
        set_spells_available();
    }
    if (townType == eTownTower && buildingId == LIBRARY_ID) {
        set_spells_available();
    }
    GiveSpells(NULL);

    if (!Era::showTown(*this)
        && ((IsCapitol() && !hadCapitol)
            || (IsCastle() && !hadFort)))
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

// A map can give a Shipyard to a town with no water beside it. Such a
// town has no berth; the original looked for the boat at 255, 255,
// outside the map.
void town::update_shipyard()
{
    if (!HasBuilding(DOCK_ID, true) || !CanBuildDock())
        return;
    type_point point(boatX, boatY, mapZ);

    NewmapCell* cell = gpGame->get_cell(point);
    if (!cell->is_trigger
        || (cell->type != BOAT && cell->type != HERO)) {
        if (!HasBuilding(DOCK_WITH_BOAT_ID, false))
            return;
        populationMask &= ~bitNumber[DOCK_WITH_BOAT_ID];
        update_full_building_mask();
    } else if (!HasBuilding(DOCK_WITH_BOAT_ID, true)) {
        create_building(DOCK_WITH_BOAT_ID);
        return;
    }
}

bool town::buy_building(type_building_id building)
{
    if (playerOwner < 0)
        return false;
    const type_building_id order = building;
    if (Era::lacksHall(*this)) {
        if (builtThisTurn || gpGame->IsHuman(playerOwner))
            return false;
        building = HALL_VILLAGE_ID;
    } else if (!can_build(building))
        return false;
    i32* costs = get_build_cost_array(building);
    i32 resource;
    playerData* player = &gpGame->player[playerOwner];
    if (!player->IsHuman()) {
        AI_trade_resources(playerOwner, costs, 1);
        if (builtThisTurn)
            return false;
    }
    if (!Era::constructing(*this, building))
        return false;
    for (resource = 0; resource < NUM_RESOURCES; resource++) {
        if (player->resources[resource] < costs[resource])
            return false;
    }
    for (resource = 0; resource < NUM_RESOURCES; resource++)
        player->resources[resource] -= costs[resource];
    finishBuildingPurchase(building);
    // A replacement hall used today's construction. The requested tavern,
    // market or other building is still unavailable to the calling AI.
    return building == order;
}

// Both cash and financed purchases finish only after payment. Building
// scripts can observe the player's resources and outstanding debt here.
void town::finishBuildingPurchase(type_building_id building)
{
    BuildBuilding(building, true, true);
    Era::constructed(*this, building);
}

bool town::CanBuildDock() const
{
    return boatX != TOWN_DOCK_SITE_NONE;
}

// Never read.
void town::CalcNumLevelArchers(i32* numArchers, i32* archerLevel)
{
    const i32 kArcherLevel = 10;
    *archerLevel = kArcherLevel;
    i32 archerCount = 4;
    for (i32 building = 0; building < MAX_BUILDING_TYPE; building++) {
        if (is_legal_building(type_building_id(building))
                && HasBuilding(building, false))
            archerCount++;
    }
    *numArchers = archerCount;
}

i32 town::get_castle_growth_bonus(TCreatureType creature) const
{
    if (HasBuilding(CASTLE_CASTLE_ID, false))
        return Era::castleGrowth(townType, creature, akCreatureTypeTraits[creature].growthRate);
    if (HasBuilding(CASTLE_CITADEL_ID, false))
        return akCreatureTypeTraits[creature].growthRate / 2;
    return 0;
}

i32 town::baseGoldIncome() const
{
    i16 income = 500;
    if (HasBuilding(HALL_TOWN_ID, false))
        income = 1000;
    if (HasBuilding(HALL_CITY_ID, false))
        income = 2000;
    if (HasBuilding(HALL_CAPITOL_ID, false))
        income = 4000;
    if (HasBuilding(HOLY_GRAIL_ID, true))
        income += 5000;
    return income;
}

i32 town::get_gold_income(bool include_silo) const
{
    i64 total = Era::incomeOf(*this, baseGoldIncome());
    if (include_silo && HasBuilding(MARKETPLACE_SILO_ID, false))
        total += get_silo_income()[GOLD];
    return total > INT_MAX ? INT_MAX : i32(total);
}

type_building_id town::get_horde(i32 dwelling) const
{
    if (!HasBuilding(DWELLING_0_ID + dwelling, true))
        return MAX_BUILDING_TYPE;
    for (i32 slot = 0; slot < TOWN_HORDE_SLOTS; slot++) {
        if (HasBuilding(g_hordeBuildings[slot], true)) {
            if (const_horde_effects[townType][slot].dwelling == dwelling)
                return g_hordeBuildings[slot];
        }
    }
    return MAX_BUILDING_TYPE;
}

i32 town::get_horde_bonus(i32 dwelling) const
{
    if (!HasBuilding(DWELLING_0_ID + dwelling, true))
        return 0;
    i32 bonus = 0;
    for (i32 slot = 0; slot < TOWN_HORDE_SLOTS; slot++) {
        if (HasBuilding(g_hordeBuildings[slot], true)) {
            if (const_horde_effects[townType][slot].dwelling == dwelling)
                bonus = const_horde_effects[townType][slot].bonus;
        }
    }
    return bonus;
}

i32 town::get_statue_of_legion_bonus(i32 dwelling) const
{
    i32 bonus = 0;
    if (playerOwner >= 0 && gpGame->player[playerOwner].hasGivenArtifact(eArtifactStatueOfLegion)) {
        i32 growth;
        TCreatureType creature = gDwellingType[townType][dwelling];
        growth = akCreatureTypeTraits[creature].growthRate;
        growth += get_castle_growth_bonus(creature);
        bonus = growth / 2;
    }
    return bonus;
}

// Only equipped Legion pieces count. A visiting hero may already be
// on the town's map cell before occupyingHero is set.
i32 town::get_legion_bonus(i32 dwelling) const
{
    i32 level = dwelling % kNumCreatureTypesPerTown + 1;
    hero* visitingHero = NULL;
    hero* pGarrisonHero = NULL;
    i32 bonus = 0;

    if (garrisonHero >= 0)
        pGarrisonHero = gpGame->GetHero(garrisonHero);

    if (occupyingHero >= 0) {
        visitingHero = gpGame->GetHero(occupyingHero);
    } else {
        NewmapCell* cell = gpGame->get_cell(get_location());
        if (cell->type == HERO)
            visitingHero = gpGame->GetHero(cell->GetHeroId());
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
i16 town::get_growth_rate(i16 dwelling) const
{
    const i16 growth = baseGrowth(dwelling);
    return growth > 0 ? i16(min(Era::growthOf(*this, dwelling, growth), SHRT_MAX)) : growth;
}

i16 town::baseGrowth(i16 dwelling) const
{
    i16 slot;
    i16 growth = 0;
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

void town::increase_population(TCreatureType bonus_creature,
                               TCreatureType alternate_bonus, i32 bonus_amount)
{
    for (i16 dwelling = 0; dwelling < TOWN_DWELLING_SLOTS; dwelling++) {
        i16 growth = get_growth_rate(dwelling);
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

void town::change_generator_bonus(TCreatureType creature, i32 change)
{
    i32 slot;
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

static void show_building_rewards(const town* this_town,
                           std::vector<type_dialog_resource>& rewards)
{
    i32 i;
    std::string msg;
    for (i = 0; i < rewards.size(); i++) {
        if (i > 0) {
            if (i == rewards.size() - 1)
                msg += (*GameText)[GENERAL_TEXT_LIST_AND];
            else
                msg += ", ";
        }
        msg += GetBuildingName(this_town->GetTownType(), rewards[i].qualifier);
    }
    msg = format_string((*GameText)[GENERAL_TEXT_EVENT_BUILDINGS_FORMAT],
                         this_town->get_name(), msg.c_str());
    if (gpCurPlayer->IsLocalHuman()
        && giCurPlayer == this_town->playerOwner)
        extended_dialog(msg.c_str(), rewards);
    rewards.clear();
}

// The message format supplies the first count. Include the others
// immediately before the corresponding creature names.
static void show_creature_rewards(const town* this_town,
                           std::vector<type_dialog_resource>& rewards)
{
    i32 i;
    i32 count;
    std::string msg;
    for (i = 0; i < rewards.size(); i++) {
        count = highWord(rewards[i].qualifier);
        const TCreatureType creature = TCreatureType(lowWord(rewards[i].qualifier));
        if (i > 0) {
            if (i == rewards.size() - 1)
                msg += (*GameText)[GENERAL_TEXT_LIST_AND];
            else
                msg += ", ";
            msg += format_string("%d ", count);
        }
        msg += GetArmyName(creature, count);
    }
    count = highWord(rewards[0].qualifier);
    msg = format_string((*GameText)[GENERAL_TEXT_EVENT_CREATURES_FORMAT],
                         count, msg.c_str(), this_town->get_name());
    if (gpCurPlayer->IsLocalHuman()
        && giCurPlayer == this_town->playerOwner)
        extended_dialog(msg.c_str(), rewards);
    rewards.clear();
}

// Retail bug: The event loop tests 44 bits, but each row of building
// IDs has only 41 entries. Bits 41 through 43 index past the row.
void town::give_event_reward(const TTownEvent& thisEvent)
{
    i32 i;
    i64 reward_mask = 0;
    i64 exclude_mask = get_building_mask();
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
                reward.qualifier = packWords(
                    gDwellingType[townType][i + kNumCreatureTypesPerTown],
                    thisEvent.generatorBonuses[i]);
                rewards.push_back(reward);
            } else if (HasBuilding(DWELLING_0_ID + i, true)) {
                population[i] += thisEvent.generatorBonuses[i];
                reward.resource = RES_MONSTER;
                reward.qualifier = packWords(gDwellingType[townType][i],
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

static bool check_shipyard_square(town* current_town, i32 x, i32 y)
{
    if (x < 0 || x >= MAP_WIDTH || y < 0 || y >= MAP_HEIGHT)
        return false;

    NewmapCell* cell = gpGame->worldMap.cell(x, y, current_town->mapZ);
    if (cell->GroundSet != eTerrainWater)
        return false;
    if (cell->IsBlocked)
        return false;
    if (cell->is_trigger && cell->type != BOAT)
        return false;
    current_town->boatX = static_cast<u8>(x);
    current_town->boatY = static_cast<u8>(y);
    return true;
}

static void initialize_buildings(town* current_town, const TownExtra* town_setup)
{
    i32 i;
    i32 j;
    memset(current_town->population, 0, sizeof(current_town->population));
    current_town->set_mask(0);
    current_town->create_building(HALL_VILLAGE_ID);

    i64 disabled_buildings = 0;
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

        i64 built_mask = 0;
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
            // A town below on a mirrored map has the second dwelling when
            // the one above has it; the roll is made all the same. In ERA a
            // player's town with a fort always has both.
            const bool second = Era::plugins() || Random(1, 100) <= 30;
            if (gMirroredMap.active && current_town->mapZ == MAP_LEVEL_UNDERGROUND) {
                const town* first = gpGame->GetTown(
                    gpGame->GetTownId(current_town->mapX, current_town->mapY,
                                      MAP_LEVEL_SURFACE));
                if (first && first->HasBuilding(DWELLING_1_ID, true))
                    current_town->create_building(DWELLING_1_ID);
            } else if (second) {
                current_town->create_building(DWELLING_1_ID);
            }
        }
    } else {
        current_town->create_building(DWELLING_0_ID);
        current_town->create_building(DWELLING_1_ID);
    }
}

// A custom army can specify a random creature tier. Negative IDs encode
// the tier and whether to use its upgrade.
static void initialize_army(town* current_town, const TownExtra* town_setup)
{
    i32 slot;
    TCreatureType troop;
    i32 tier;

    const i32 neutralTiers = 4;
    static i32 probability[neutralTiers] = { 33, 33, 20, 13 };

    static i32 quantity_low[neutralTiers] = { 8, 5, 3, 1 };

    static i32 quantity_high[neutralTiers] = { 15, 7, 5, 3 };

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

i32 g_siloIncome[kNumTownTypes][NUM_RESOURCES] = {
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

void town::initialize(const TownExtra* town_setup)
{
    townType = static_cast<i8>(town_setup->townType);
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
void town::update_full_building_mask()
{
    full_building_mask = populationMask;
    for (i32 i = 0; i < MAX_BUILDING_TYPE; i++)
        if (HasBuilding(i, false))
            full_building_mask |= included_buildings[townType][i];
}

bool town::can_build(i16 building_id) const
{
    if (gpGame->TownAlreadyBuiltOn(id))
        return false;
    if (!is_legal_building(type_building_id(building_id)))
        return false;
    if (building_id == DOCK_ID)
        return CanBuildDock();
    if (building_id == HALL_CAPITOL_ID)
        return !gpGame->player[playerOwner].HasCapitol();
    i64 requirements = gHierarchyMask[townType][building_id];
    i64 building_mask = get_building_mask();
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
bool town::can_ever_build(type_building_id building_id) const
{
    if (!is_legal_building(building_id))
        return false;
    if (building_id == DOCK_ID)
        return CanBuildDock();
    if (building_id == HALL_CAPITOL_ID
        && gpGame->player[playerOwner].HasCapitol())
        return false;
    i64 requirements = gHierarchyMask[townType][building_id];
    if ((requirements & (legal_buildings | full_building_mask))
        == requirements)
        return true;
    return false;
}

i64 town::get_buildable_mask() const
{
    i64 built_mask = get_building_mask();
    i64 requirements;
    i64 result = 0;
    for (i32 building = 0; building < MAX_BUILDING_TYPE; building++) {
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

i32* town::get_build_cost_array(type_building_id building) const
{
    if (building < SPECIAL_BUILDING_ID)
        return NeutralBuildingCosts[building];
    if (building < DWELLING_0_ID)
        return SpecialBuildingCosts[townType][building - SPECIAL_BUILDING_ID];
    return DwellingCosts[townType][building - DWELLING_0_ID];
}

void town::get_build_cost(type_building_id building, i32 resources[]) const
{
    const i32* costs = get_build_cost_array(building);
    memcpy(resources, costs, NUM_RESOURCES * sizeof(i32));
}

i16 town::get_build_cost(type_building_id building, EGameResource types[],
                         i32 amounts[]) const
{
    i16 resource;
    i16 count = 0;
    const i32* costs = get_build_cost_array(building);
    memset(amounts, 0, NUM_RESOURCES * sizeof(i32));
    for (resource = 0; resource < NUM_RESOURCES; resource++) {
        if (costs[resource] > 0) {
            types[count] = EGameResource(resource);
            amounts[count++] = costs[resource];
        }
    }
    return count;
}

type_horde_effect* town::get_horde_effect(type_building_id building) const
{
    i16 slot;
    for (slot = 0; slot < TOWN_HORDE_SLOTS; slot++) {
        if (g_hordeBuildings[slot] == building)
            break;
    }
    if (slot >= TOWN_HORDE_SLOTS)
        return NULL;
    return &const_horde_effects[townType][slot];
}

i32* town::get_silo_income() const
{
    return g_siloIncome[townType];
}

bool town::is_legal_building(type_building_id building) const
{
    return (legal_buildings & bitNumber[building]) != 0;
}

void town::set_legal_buildings(i64 disabled_buildings)
{
    legal_buildings = gTownEligibleBuildMask[townType] & ~disabled_buildings;
}

// Tests whether the map disables a building normally available here.
bool town::is_disabled(type_building_id building) const
{
    if (is_legal_building(building))
        return false;
    return (gTownEligibleBuildMask[townType] & bitNumber[building]) != 0;
}

void town::hire(hero* new_hero, i32 player_id)
{
    // The HD edition takes the hero off the map first: placing a hero
    // still marked as on the map would leave its cell unchanged.
    if (gHDOptions.active && kHDFixAutofixMap && new_hero->is_on_map()) {
        gpGame->LogMapRepair("hired hero", "hero %d %s was still marked as on the map",
                             new_hero->id, new_hero->name);
        new_hero->forget_cell();
    }

    playerData* player = &gpGame->player[player_id];
    THeroID heroId = new_hero->id;
    i32 recruitSlot;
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

void town::PlaceInMap(THeroID hero_id, i32 player_id, bool reset_flags)
{
    hero* newHero = gpGame->GetHero(hero_id);
    newHero->PlaceInMap(player_id, get_location(), reset_flags);
}

TTerrainType town::GetNativeTerrain() const
{
    return townManager::GetNativeTerrain(GetTownType());
}

const char* town::get_name() const
{
    const type_point place(mapX, mapY, mapZ);
    const char* original = cName.original().c_str();
    const char* translated = language::Translated(original, MAP_TEXT_TOWN_NAME, place);
    const char* own = language::TownName(translated ? translated : original, GetTownType());
    if (own)
        return own;
    return translated ? translated : cName.shown(MAP_TEXT_TOWN_NAME, place);
}

const char* town::GetTypeName() const
{
    return townManager::GetTownTypeName(GetTownType());
}

armyGroup& town::get_army()
{
    return defenders();
}

const armyGroup& town::get_army() const
{
    return const_cast<town*>(this)->get_army();
}

armyGroup& town::defenders()
{
    if (garrisonHero < 0)
        return town_army;
    return gpGame->GetHero(garrisonHero)->heroArmy;
}

type_building_id town::UpgradedDwellingID(type_building_id id)
{
    if (id == HORDE_ID)
        return HORDE_UPG_ID;
    if (id == HORDE_2_ID)
        return HORDE_2_UPG_ID;
    return type_building_id(id + kNumCreatureTypesPerTown);
}

static void InitializeBuildingCosts(i32* costs,
                                    const std::vector<char*>& resource);

i32 town::NeutralBuildingCosts[SPECIAL_BUILDING_ID][NUM_RESOURCES];
i32 town::SpecialBuildingCosts[kNumTownTypes][TOWN_SPECIAL_BUILDING_COST_ROWS][NUM_RESOURCES];
i32 town::DwellingCosts[kNumTownTypes][TOWN_DWELLING_SLOTS][NUM_RESOURCES];

bool town::InitializeBuildingCostsTables()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        "building.txt");
    i32 building;
    i32 type;
    if (!sheet)
        return false;

    i32 row = 0;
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

static void InitializeBuildingCosts(i32* costs,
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
