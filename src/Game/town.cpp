#include "va.h"

#include <algorithm>
#include <stdlib.h>
#include <string.h>

#include "town.h"

#include "advmgr.h"
#include "adventuremapwindow.h"
#include "creaturetype.h"
#include "cursor.h"
#include "events.h"
#include "exec.h"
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
DATA(0x006888c0) int g_eventBuildingIds[kNumTownTypes][TOWN_EVENT_BUILDING_SLOTS] = {
    {
    11, 12, 13, 7, 8, 9, 5, 16,
    14, 15, 44, 0, 1, 2, 3, 4,
    6, 26, 17, 22, 21, 44, 30, 37,
    44, 31, 38, 44, 32, 39, 18, 33,
    40, 44, 34, 41, 44, 35, 42, 36,
    43
},
    {
    11, 12, 13, 7, 8, 9, 5, 16,
    14, 15, 44, 0, 1, 2, 3, 4,
    6, 26, 17, 21, 22, 44, 30, 37,
    44, 31, 38, 18, 32, 39, 44, 33,
    40, 44, 34, 41, 24, 35, 42, 36,
    43
},
    {
    11, 12, 13, 7, 8, 9, 5, 16,
    14, 15, 17, 0, 1, 2, 3, 4,
    6, 26, 22, 23, 21, 44, 30, 37,
    44, 31, 38, 18, 32, 39, 44, 33,
    40, 44, 34, 41, 44, 35, 42, 36,
    43
},
    {
    11, 12, 13, 7, 8, 9, 5, 16,
    14, 15, 44, 0, 1, 2, 3, 4,
    6, 26, 21, 22, 23, 44, 30, 37,
    18, 31, 38, 44, 32, 39, 24, 33,
    40, 44, 34, 41, 44, 35, 42, 36,
    43
},
    {
    11, 12, 13, 7, 8, 9, 5, 16,
    14, 15, 44, 0, 1, 2, 3, 4,
    6, 26, 17, 21, 22, 44, 30, 37,
    18, 31, 38, 44, 32, 39, 44, 33,
    40, 44, 34, 41, 44, 35, 42, 36,
    43
},
    {
    11, 12, 13, 7, 8, 9, 5, 16,
    14, 15, 17, 0, 1, 2, 3, 4,
    6, 26, 21, 22, 23, 44, 30, 37,
    18, 31, 38, 44, 32, 39, 44, 33,
    40, 44, 34, 41, 44, 35, 42, 36,
    43
},
    {
    11, 12, 13, 7, 8, 9, 5, 16,
    14, 15, 44, 0, 1, 2, 3, 4,
    6, 26, 17, 21, 22, 23, 30, 37,
    18, 31, 38, 44, 32, 39, 44, 33,
    40, 44, 34, 41, 44, 35, 42, 36,
    43
},
    {
    11, 12, 13, 7, 8, 9, 5, 16,
    14, 15, 44, 0, 1, 2, 3, 4,
    6, 26, 17, 21, 22, 44, 30, 37,
    18, 31, 38, 44, 32, 39, 44, 33,
    40, 44, 34, 41, 44, 35, 42, 36,
    43
},
    {
    11, 12, 13, 7, 8, 9, 5, 16,
    14, 15, 17, 0, 1, 2, 3, 4,
    6, 26, 21, 44, 44, 44, 30, 37,
    18, 31, 38, 44, 32, 39, 44, 33,
    40, 44, 34, 41, 44, 35, 42, 36,
    43
}
};

// Each pair gives a horde building and its upgrade. Its position
// selects the column of town::const_horde_effects.
//
// Evidence: Complete 0x642e20 and Dreamcast 0x1b3fd8. All readers
// are in this file. The original table name is unknown.
DATA(0x00642e20)
const type_building_id g_hordeBuildings[] = {
    HORDE_ID, HORDE_UPG_ID, HORDE_2_ID, HORDE_2_UPG_ID
};

// Defined with a zero: retail lays it out behind town's walk-ordered .bss
// (docs/vc6/data-layout.md), and Dreamcast's town.cpp keeps it in .data.
DATA(0x006aa5f0) int bEnteringTown = 0;

// Retail .bss 0x6a8bb8, nine 0x160-stride rows to 0x6a9818. Ownership: the DC
// data segment brackets it with town's other statics
// (NeutralBuildingCosts 0003:35990 / DwellingCosts 0003:36e54), and
// the retail .bss walk places it between smackmgr's tail (0x69fe5c)
// and widget's 0x6aac68 - the band this TU's text (0x5bde80) links in.
// Filled by initialize.cpp's create_included_masks; read by the
// can_build/can_ever_build family (0x5c0d20..0x5c0f20).
DATA(0x006a8bb8)
__int64 town::included_buildings[kNumTownTypes][MAX_BUILDING_TYPE];

// The saved-game town name became a length-prefixed string at save
// version 25; before it, thirteen fixed bytes.
const int g_saveVersionTownNameString = 25;
const int g_townNameFixedLength = 13;

// E:\gamedcs\town.cpp:458, promoted from the carcass. Complete widens the
// Dreamcast signature with the save version - retail is `ret 8` where save
// below is `ret 4` - because only the reader has to cope with the old
// fixed-width name. Its two callers are game::Load's town pool and
// CCombatInitMsg::read, which deserializes the by-value town it carries.

// Every offset the body touches is already in town.h: the ten leading
// bytes, the garrison at +0xe0, the two hero ids through game.h's
// LoadHeroId, the name into kb's shared gText buffer, then population,
// generatorBonus, mageGuildSpellCounts, the three building masks, the
// mage-guild spell grid, a 70-BYTE buffer unpacked one BIT at a time into
// the bitset<70>, and a packed byte that splits three ways.
// DC rows put each checked read call and its compare on separate lines, like
// game::Save's DC-named `count = gzwrite(...)` idiom, so every checked read
// stores its byte count before the test. The modern name length comes from
// the little-endian value reader; Mac 0x1b1f70..0x1b2010 shows the scalar
// read/byte swap, payload read/NUL and ordinary string assignment in each
// version arm.
// DC locals: char_buffer, uchar_buffer, and inBuf[70].
VA(0x005bcd60, 0x586)
DC_ADDRESS(0x165628, 0x360)
MAC_ADDRESS(0x1b1c9c, 0x5f4)  // carcass promotion; anchor-callee armyGroup::load + LoadHeroId; callers game::Load and CCombatInitMsg::read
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

    if (saveVersion >= g_saveVersionTownNameString) {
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

// the mirror of load above. It always writes the
// modern length-prefixed name, packs pond_resource/pond_amount/
// ManaVortexFull back into one byte, and re-packs the bitset<70> into 70
// bytes of which only the first nine carry bits.
VA(0x005bd2f0, 0x402)
DC_ADDRESS(0x165988, 0x3d4)
MAC_ADDRESS(0x1b2290, 0x5e8)  // carcass promotion; anchor-callee armyGroup::save; caller game::Save's town pool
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

// Dreamcast town.cpp:764 calls the Town.h HasBuilding accessor.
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
        frame = townType * 2 + 18;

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
    for (i = 0; i < 4; ++i) {
        if (thisGenerator.type[i] != eCreatureNone)
            ++creatureCount;
    }

    if (creatureCount == 0)
        return;
    creatureCount = rand() % creatureCount;
    for (i = 0; i < 4; ++i) {
        if (thisGenerator.type[i] != eCreatureNone
            && creatureCount-- == 0)
            break;
    }
    summoningType = thisGenerator.type[i];
    summoningPopulation = akCreatureTypeTraits[summoningType].growthRate;
}

// The bitset proxy is compared with zero rather than negated.
VA(0x005bd8e0, 0x551)
DC_ADDRESS(0x165ea0, 0x568)
MAC_ADDRESS(0x1b2b88, 0x700)
OD_ADDRESS(0x6cf2b0, 0x59a)
DC_LOC(798, 95)
void town::ApplySpecialBuildingEffect(hero* townHero)
{
    if (townType == eTownDungeon && ManaVortexFull
        && HasBuilding(EXTRA_0_ID, false)) {
        int maxMana = townHero->GetMaxMana() * 2;
        if (townHero->mana < maxMana) {
            if (gpGame->IsLocalHuman(playerOwner))
                NormalDialog((*GameText)[GENERAL_TEXT_MANA_VORTEX_VISIT], // Mana Vortex
                             NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                             -1, 0);
            townHero->mana = static_cast<short>(maxMana);
            ManaVortexFull = false;
        }
    }

    if (townType == eTownCastle && HasBuilding(EXTRA_0_ID, false)
        && !(townHero->flags & hero::HERO_FLAG_VISITED_STABLES)) {
        townHero->flags |= hero::HERO_FLAG_VISITED_STABLES;
        townHero->maxMobility += stables_bonus;
        townHero->currMobility += stables_bonus;
        if (gpGame->IsLocalHuman(townHero->playerOwner))
            NormalDialog((*GameText)[GENERAL_TEXT_STABLES_VISIT], // Stables
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
    }

    if (townType == eTownTower && HasBuilding(EXTRA_2_ID, false)
        && townHero->TownSpecialGrantedMask[id] == 0) {
        townHero->TownSpecialGrantedMask[id] = true;
        townHero->AdjustPrimarySkill(ePriSkillKnowledge, 1);
        if (gpGame->IsLocalHuman(townHero->playerOwner))
            NormalDialog(
                (*GameText)[GENERAL_TEXT_WALL_OF_KNOWLEDGE_VISIT], // Wall of Knowledge
                NORMAL_DIALOG_DEFAULT, -1, -1, RES_PRIMARY_SKILL_KNOWLEDGE, 1,
                -1, 0, -1, 0, -1, 0);
    }

    if (townType == eTownInferno && HasBuilding(EXTRA_2_ID, false)
        && townHero->TownSpecialGrantedMask[id] == 0) {
        townHero->TownSpecialGrantedMask[id] = true;
        townHero->AdjustPrimarySkill(ePriSkillPower, 1);
        if (gpGame->IsLocalHuman(townHero->playerOwner))
            NormalDialog(
                (*GameText)[GENERAL_TEXT_ORDER_OF_FIRE_VISIT], // Order of Fire
                NORMAL_DIALOG_DEFAULT, -1, -1, RES_PRIMARY_SKILL_POWER, 1,
                -1, 0, -1, 0, -1, 0);
    }

    if (townType == eTownDungeon && HasBuilding(EXTRA_2_ID, false)
        && townHero->TownSpecialGrantedMask[id] == 0) {
        int experience = static_cast<int>(
            townHero->GetExperienceBonusFactor() * 1000.0f);
        if (gpGame->IsLocalHuman(townHero->playerOwner))
            NormalDialog(
                (*GameText)[GENERAL_TEXT_BATTLE_SCHOLAR_ACADEMY_VISIT], // Battle Scholar Academy
                NORMAL_DIALOG_DEFAULT, -1, -1, RES_EXPERIENCE, experience,
                -1, 0, -1, 0, -1, 0);
        townHero->TownSpecialGrantedMask[id] = true;
        townHero->GiveExperience(experience, 1, true);
    }

    if (townType == eTownStronghold && HasBuilding(EXTRA_2_ID, false)
        && townHero->TownSpecialGrantedMask[id] == 0) {
        if (gpGame->IsLocalHuman(townHero->playerOwner))
            NormalDialog(
                (*GameText)[GENERAL_TEXT_HALL_OF_VALHALLA_VISIT], // Hall of Valhalla
                NORMAL_DIALOG_DEFAULT, -1, -1, RES_PRIMARY_SKILL_ATTACK, 1,
                -1, 0, -1, 0, -1, 0);
        townHero->TownSpecialGrantedMask[id] = true;
        townHero->AdjustPrimarySkill(ePriSkillAttack, 1);
    }

    if (townType == eTownFortress && HasBuilding(SPECIAL_BUILDING_ID, false)
        && townHero->TownSpecialGrantedMask[id] == 0) {
        if (gpGame->IsLocalHuman(townHero->playerOwner))
            NormalDialog(
                (*GameText)[GENERAL_TEXT_CAGE_OF_WARLORDS_VISIT], // Cage of Warlords
                NORMAL_DIALOG_DEFAULT, -1, -1, RES_PRIMARY_SKILL_DEFENSE, 1,
                -1, 0, -1, 0, -1, 0);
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
    townType = 0;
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
    playerOwner = -1;
    garrisonHero = eHeroNone;
    int slot;
    MEMSET(town_army.armies, eCreatureNone, sizeof(town_army.armies), slot);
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
            for (slot = 0; slot <= TOWN_DWELLING_COUNT; slot++) {
                if (creature == gDwellingType[typeIndex][slot])
                    break;
            }
            if (slot <= TOWN_DWELLING_COUNT) {
                effect->dwelling = slot;
                slot += TOWN_DWELLING_COUNT;
                upgrade->creature = gDwellingType[typeIndex][slot];
                upgrade->dwelling = slot;
                upgrade->bonus = effect->bonus;
            }
        }
    }
}

// Dreamcast town.cpp:968 retains the short-circuit get_army / HasCreatures
// expression. Original HasGarrison QAAHXZ proves an int result.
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
            // SoD 3.1 (replaced in Complete): the Conflux grail taught every
            // enabled spell. English 3.2 and Complete add the wisdom level
            // bound and the Titan's Lightning Bolt exclusion: the two tests
            // behind the disabled-mask one. The rest is the SoD body.
            for (int spell = 0; spell < kNumSpells; ++spell) {
                if (SpellDisabledMask[spell])
                    continue;
                if (akSpellTraits[spell].m_level
                        >= currentHero->SSLevel[eSecSkillWisdom] + 3)
                    continue;
                if (spell == eSpellTitansLightningBolt)
                    continue;
                currentHero->AddSpell(spell);
            }
            continue;
        }
        for (int level = 0;
             level < currentHero->SSLevel[eSecSkillWisdom] + 2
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
    if (giHighMemBuffer + 0x514 > 0xb54)
        gAdvDisposeLevel = 2;
    else if (giHighMemBuffer + 0x514 > 0x320)
        gAdvDisposeLevel = 1;

    gpTownManager->SetTown(this);
    gpExec->CallManager(gpTownManager);

    int heroId = gpTownManager->currTown->occupyingHero;
    if (heroId != -1) {
        hero* visitingHero = gpGame->GetHero(heroId);
        if (visitingHero->playerOwner == giCurWatchPlayer)
            gpAdvManager->SetHeroContext(visitingHero->id, 0, false, true);
    }
    gAdvDisposeLevel = 0;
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
    player->towns[player->numTowns - 1] = -1;
    if (player->currTown == id)
        player->currTown = -1;
    player->numTowns--;
    gpAdvManager->advWindow->UpdateTownLocators(0, true, true);
    gpGame->townPool[id].playerOwner = -1;
    playerOwner = -1;
}

// Dreamcast town.cpp:1106 calls town::PlaceInMap after moving the garrison
// hero to the visiting slot.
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

// Exchanges the two resident heroes, removes the departing visitor from the
// acting player's roster and map cell, broadcasts the hide change, then
// places the departing garrison hero on the town tile. The two
// adventure-view latches are cleared only when the hidden hero was both
// current and locally owned. Dreamcast splits the exchange over lines
// 1115-1117 (std::swap here); DC 1124 constructs the hide message and sends
// it on one line with no recorded local.
VA(0x005be450, 0x1AC)
DC_ADDRESS(0x166864, 0xea)
MAC_ADDRESS(0x1b3910, 0x1ac)  // anchor-global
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
        gpCurPlayer->currHero = -1;
        if (giCurPlayer == visitingHero->playerOwner) {
            gpAdvManager->cursorVisible = false;
            gpAdvManager->bCurHeroMobile = false;
        }
    }

    // Dreamcast town.cpp:1143 retains the ordinary town::PlaceInMap call.
    PlaceInMap(pGarrisonHero->id, playerOwner, false);
}

// SoD 0x6d0440 puts the four scalar locals before the prohibited mask.
// The same SpellID indexes the traits and goes into the town's spell
// array. With an int and casts at the two stores, Complete retains a
// bitset::_Tidy call that it expands with the SpellID loop.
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
        // Complete builds this mask one bit at a time with set(position,bool).
        prohibited[spell] =
            SpellDisabledMask[spell] || gpGame->m_spellDisabledInfo[spell];
    }

    // DC town.cpp:1192 names reference::operator= at the tail.
    for (level = 1; level <= 5; ++level) {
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

    for (level = 5; level > 0; --level) {
        if (HasBuilding(level - 1, false))
            break;
    }
    mageLevel = static_cast<signed char>(level);
    set_spells_available();
}

// SoD puts count at -8 and initializes level at -12 after clearing
// the array (0x6d0811). Only the loop uses level. Declaring both at
// function scope makes Complete expand another HasBuilding in BuildBuilding.
DC_ADDRESS(0x166b64, 0xa4)
MAC_ADDRESS(0x1b3d54, 0xe8)
DC_LOC(1206, 14)
void town::set_spells_available()
{
    int count;
    memset(maxTownSpellAvailable, 0, sizeof(maxTownSpellAvailable));
    for (int level = 1; level <= mageLevel; level++) {
        count = gSpellLimits[level - 1];
        if (townType == eTownTower && HasBuilding(EXTRA_1_ID, true))
            count++;
        while (count > 0
               && townSpells[level - 1][count - 1] == eSpellNone)
            count--;
        maxTownSpellAvailable[level - 1] = count;
    }
}

// Keep the requested building separate from the installed result: upgrading
// a horde changes the result, while population and later building checks
// still use the request.
VA(0x005be930, 0x330)
DC_ADDRESS(0x166c08, 0x2ce)
MAC_ADDRESS(0x1b3e3c, 0x3a0)  // body (built-mask OR) + order-map
DC_LOC(1226, 81)
type_building_id town::create_building(type_building_id building)
{
    int slot;
    // Dreamcast CodeView names this short local `dwelling`.
    short dwelling;
    type_building_id built = building;
    populationMask |= bitNumber[building];
    populationMask &= ~included_buildings[townType][building];

    for (slot = 0; slot < TOWN_HORDE_SLOTS; slot++) {
        dwelling = const_horde_effects[townType][slot].dwelling;
        if (building == g_hordeBuildings[slot]) {
            populationMask &= ~bitNumber[DWELLING_0_ID + dwelling];
            if (dwelling < TOWN_DWELLING_COUNT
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

// Dreamcast town.cpp:2087 copies the mask before the building loop.
// Dreamcast's scopes and rows give the statement shapes below: unbraced
// arms at lines 1353/1355, 1367 and 1385 (one scope each), a braced body at
// 1378 (a coincident pair), and the cell fetched on line 1372 before
// ConvertObject on 1373. The locals are the unoptimized SoD 3.1 game's
// (versions/sod-chs-2000, 0x6d0fb0: one /Od frame slot per local, in
// declaration order): hadFort, hadCapitol, then built from create_building,
// and ONE hero pointer, declared behind the cell block, that both
// special-effect arms assign. That declaration order takes this body from
// 99.58% to exact.
VA(0x005bede0, 0x427)
DC_ADDRESS(0x166fc8, 0x202)
MAC_ADDRESS(0x1b43ac, 0x420)  // anchor-global
OD_ADDRESS(0x6d0fb0, 0x2a5)
DC_LOC(1340, 70)
type_building_id town::BuildBuilding(int buildingId,
                                     bool SetBuiltFlag,
                                     bool apply_special_effect)
{
    bool hadFort = IsCastle();
    bool hadCapitol = IsCapitol();
    type_building_id built = create_building(type_building_id(buildingId));

    if (SetBuiltFlag && buildingId != DOCK_WITH_BOAT_ID) {
        if (gpGame->sSetup.difficulty >= 2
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
    if (townType == eTownTower && buildingId == EXTRA_1_ID)
        set_spells_available();
    GiveSpells(NULL);

    if ((IsCapitol() && !hadCapitol)
        || (IsCastle() && !hadFort))
    {
        NewmapCell* cell = gpGame->worldMap.cell(mapX, mapY, mapZ);
        gpGame->ConvertObject(cell);
    }
    if (gpGame->sMapHeader.m_victoryCondition.CheckForUpgradedTown()) {
        CheckEndGame(0);
    }

    if (townType == eTownTower) {
        if (buildingId == EXTRA_0_ID)
            gpGame->SetVisibility(mapX, mapY, mapZ, playerOwner, 20, false);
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

// Dreamcast town.cpp:1491 calls is_legal_building and HasBuilding.
// Dead in retail (never read; SoD 3.1 /Od 0x6d15f0, unconfirmed in Complete):
// 10 stored into a first local ahead of the assignment and never read, a named
// constant (name ours); Dreamcast leaves lines 1474..1477 unrecorded there.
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

// DC 1503/1504 preserve castle, citadel, then zero, as a conditional
// result.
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

// Dreamcast town.cpp:1517 names HasBuilding for the first hall check;
// all five source checks use the same built/active Town.h accessor.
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

// Dreamcast town.cpp:1539 calls HasBuilding for the dwelling and matching
// horde building.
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

// Dreamcast town.cpp:1560 calls HasBuilding for the horde-bonus gate;
// both active-mask checks use that same header boundary.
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

// Mac get_statue_of_legion_bonus calls get_castle_growth_bonus; inlined here.
//
// Evidence: get_statue_of_legion_bonus fits the SoD 3.1 jump table.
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

// Dreamcast town.cpp:1593 calls Town.h get_location and game::get_cell.
// Complete checks wielded Legion artifacts in the tier cases, while the
// older Dreamcast calls hero::HasArtifact.
VA(0x005bf900, 0x258)
DC_ADDRESS(0x1675d4, 0x172)
MAC_ADDRESS(0x1b5120, 0x2f4)
DC_LOC(1581, 52)
long town::get_legion_bonus(long dwelling) const
{
    long level = dwelling % TOWN_DWELLING_COUNT + 1;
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

// Complete applies castle growth before Legion bonuses (retail +0x69,
// Mac 0x1b54dc..0x1b5508); DC's older 1663/1669 order is different.
// Keep the canonical castle, assembled-Legion and individual-Legion calls.
// The assembled getter's const qualifier is inferred from this const caller;
// both retained bonus helpers remain exact with that connected interface.
//
// The generator-bonus term reads the member directly:
// - Retail loads it as a 16-bit word (`mov ax, word ptr [esi+4*eax+0x144]`),
//   which VC6 emits for a member operand narrowed at its use. The inlined
//   by-value long accessor Dreamcast proves (?get_generator_bonus@town@@QBAJJ@Z,
//   Town.h:305) always gives a dword load here, also through a short local
//   (97.89%); only a `const long&` return, which that name rules out, narrows.
// - The term is Complete-only: Dreamcast's body (town.cpp:1639..1674) has no
//   generator bonus, so no native body shows the accessor called at this site.
// - In the Dreamcast corpus the accessor is referenced from townmgr.obj only;
//   town.obj's own members (and ai_player.obj, philai.obj) never call it.
// - Mac 0x1b55cc loads the full word and adds it at 0x1b55dc before narrowing
//   in either spelling, so it does not separate them.
// The accessor stays the header helper its outside callers use
// (set_bonus_display).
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
    if (dwelling < TOWN_DWELLING_COUNT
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
        // Retail retains this HasBuilding call; DC also names the helper.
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
            if (playerOwner == -1)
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
    if (slot < TOWN_DWELLING_COUNT)
        generator_bonus[slot + TOWN_DWELLING_COUNT] += change;
}

// castle.h owns this prototype; town.cpp does not include castle.h.
const char* GetBuildingName(int townType, int buildingId);

// DC retains vector-reference parameters; both native caller ABIs agree.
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
        extended_dialog(msg.c_str(), rewards, -1, -1, 0);
    rewards.clear();
}

// The first count belongs to the outer sentence; only subsequent rewards
// append a count after their separator. One shared count local.
// The qualifier is the MAKELONG(creature, count) pair GiveBlackBoxReward and
// give_event_reward pack; HIWORD/LOWORD give retail's `shr 16` and word read
// from the signed long member Dreamcast records (a plain `>> 16` on it is an
// arithmetic shift, 99.45%).
VA(0x005c0400, 0x26F)
DC_ADDRESS(0x167a8c, 0x1b0)
MAC_ADDRESS(0x1b5970, 0x220)  // anchor-caller (give_event_reward)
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
        extended_dialog(msg.c_str(), rewards, -1, -1, 0);
    rewards.clear();
}

// Population is updated before writing each reward, and the eight-row
// dialog flush is checked after every dwelling iteration, including a
// zero-bonus one. Complete translates all 44 building IDs despite the legacy
// event-ID table's 41-entry row stride. DC names exclude_mask and
// reward_mask and proves a const event reference.
VA(0x005bfeb0, 0x369)
DC_ADDRESS(0x167c3c, 0x32c)
MAC_ADDRESS(0x1b5b90, 0x3f4)  // anchor-callgraph + arity (ret 4)
DC_LOC(1793, 88)
void town::give_event_reward(const TTownEvent& thisEvent)
{
    int i;
    __int64 reward_mask = 0;
    __int64 exclude_mask = get_building_mask();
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

    for (i = 0; i < TOWN_DWELLING_COUNT; i++) {
        if (thisEvent.generatorBonuses[i] != 0) {
            if (HasBuilding(DWELLING_0_UPG_ID + i, true)) {
                population[i + TOWN_DWELLING_COUNT] +=
                    thisEvent.generatorBonuses[i];
                reward.resource = RES_MONSTER;
                reward.qualifier = MAKELONG(
                    gDwellingType[townType][i + TOWN_DWELLING_COUNT],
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

// Dreamcast (line 1889, ahead of initialize_buildings at 1914) and Mac
// (0x1b5f84 before 0x1b604c) define it here. VC6 emits a file-static body
// only behind the first function that uses it, so SoD 3.1 (0x6d3140) and
// Complete (0x5c0c90) link it after initialize_buildings.
// Written as the /Od SoD 3.1 body (0x6d3140) has it: one bounds test, then
// an early return per condition, each flag read through its own NewmapCell
// bitfield. Retail folds the two flag tests into one load of the +0xc word.
// Dead in retail (never read; SoD 3.1 /Od 0x6d3140, unconfirmed in Complete):
// the terrain copied into a local nothing reads (name ours).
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
    TTerrainType terrain = cell->GroundSet;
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

// DC locals: disabled_buildings and built_mask.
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

    current_town->boatX = -1;
    current_town->boatY = -1;
    if (!(gTownEligibleBuildMask[current_town->townType] & bitNumber[DOCK_ID])
        || (!check_shipyard_square(current_town, current_town->mapX - 1,
                                   current_town->mapY + 2)
            && !check_shipyard_square(current_town, current_town->mapX + 1,
                                      current_town->mapY + 2)))
        disabled_buildings |= bitNumber[DOCK_ID];

    if (town_setup->bCustomBuildings) {
        // Editor masks have 41 columns; canonical building masks have 44.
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

// Inlined into town::initialize. Its custom army path additionally resolves
// the map format's negative random-tier IDs; DC's older body copied those
// creature IDs directly. DC initialize_army names the mutable get_army body
// at every site, including the troop-count read at town.cpp:2025. DC proves
// both initializers are file-static, in the source order
// initialize_buildings, initialize_army, town::initialize.
DC_ADDRESS(0x168330, 0xfc)
MAC_ADDRESS(0x1b648c, 0x1ac)
DC_LOC(2017, 40)
static void initialize_army(town* current_town, const TownExtra* town_setup)
{
    int slot;
    TCreatureType troop;
    int tier;

    DATA(0x00688e84) static long probability[4] = { 33, 33, 20, 13 };

    DATA(0x00688e94) static long quantity_low[4] = { 8, 5, 3, 1 };

    DATA(0x00688ea4) static long quantity_high[4] = { 15, 7, 5, 3 };

    if (town_setup->bCustomArmies) {
        for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
            current_town->get_army().numTroops[slot] =
                town_setup->townArmy.numTroops[slot];
            if (current_town->get_army().numTroops[slot] > 0) {
                troop = town_setup->townArmy.armies[slot];
                if (troop <= randomBaseCreatureLevel1) {
                    tier = (-troop - 2) / 2;
                    if (troop & 1)
                        tier += TOWN_DWELLING_COUNT;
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
        for (slot = 0; slot < 4; slot++) {
            if (Random(1, 100) <= probability[slot]) {
                troop = gDwellingType[current_town->townType][slot];
                current_town->get_army().Add(troop,
                    Random(quantity_low[slot], quantity_high[slot]),
                    -1);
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
    playerOwner = -1;
    memset(generator_bonus, 0, sizeof(generator_bonus));
    gpGame->ClaimTown(id, town_setup->playerOwner, false, false);
    initialize_army(this, town_setup);
    initialize_buildings(this, town_setup);
    update_full_building_mask();
    SpellDisabledMask = town_setup->SpellDisabledMask;
    initialize_spells(town_setup);
}

// DC records three scopes here and no more: the for statement and the if
// statement, coincident at line 2089, and the if's arm at line 2090. A
// braced body adds a block that coincides with its statement's scope
// (docs/matching/dc-line-tables.md), so neither body is braced. Lines
// 2087, 2089 and 2090 are the copy, the test and the update; VC6's bytes
// are the same with or without the braces in all three expansions.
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

// DC names the short parameter building_id and the 64-bit local
// building_mask. Its source rows retain TownAlreadyBuiltOn,
// is_legal_building, CanBuildDock and get_building_mask.
VA(0x005c0d20, 0x13D)
DC_ADDRESS(0x168504, 0x158)
MAC_ADDRESS(0x1b67f8, 0x19c)  // anchor-global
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

// Dreamcast town.cpp:2141/2147 calls is_legal_building and CanBuildDock.
// Complete reads the full dword parameter and its exact symbol encodes int;
// Dreamcast's older interface records short building_id.
//
// Evidence: the type_building_id parameter fits the SoD 3.1 jump table.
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

// Dreamcast town.cpp:2188 calls CanBuildDock (Mac retains the call); town
// type and the tutorial flag are read in the loop.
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

// Evidence: the array parameters of both get_build_cost overloads fit the SoD
// 3.1 jump table.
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

DC_ADDRESS(0x168a50, 0x48)
DC_LOC(2300, 3)
bool town::is_disabled(type_building_id building) const
{
    if (is_legal_building(building))
        return false;
    return (gTownEligibleBuildMask[townType] & bitNumber[building]) != 0;
}

// Dreamcast town.cpp:2328 calls town::PlaceInMap. Complete's recruit
// alignment differs from the older Dreamcast get_alignment call at line
// 2338.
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
    for (recruitSlot = 0; recruitSlot < 2; recruitSlot++) {
        if (player->recruits[recruitSlot] == heroId)
            break;
    }

    player->resources[GOLD] -= gHeroGoldCost;
    PlaceInMap(heroId, player_id, true);
    GiveSpells(NULL);
    gpGame->replace_recruit(player_id, recruitSlot);
}

// Dreamcast town.cpp:2346 calls Town.h get_location while placing the hero.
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

// This ordinary non-const twin returns the same selected army address as the
// const overload; both fold to one retail body (Mac keeps them separate).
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
    return type_building_id(id + TOWN_DWELLING_COUNT);
}

static void InitializeBuildingCosts(int* costs,
                                    const std::vector<char*>& resource);

// The three build-cost tables town.h declares, defined here because this
// is the compiland that fills them. Their .bss extents chain exactly
// (0x6a80f8 + 17*7*4 = 0x6a82dc, + 9*9*7*4 = 0x6a8bb8 = included_buildings,
// + 9*44*8 = 0x6a9818, + 9*14*7*4 = 0x6aa5e0).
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

// Dreamcast keeps the static helper after the table loader. VC6 expands
// all three calls in the loader even with this definition order.
DC_ADDRESS(0x168d50, 0xac)
MAC_ADDRESS(0x1b71e4, 0xa4)
DC_LOC(2476, 11)
static void InitializeBuildingCosts(int* costs,
                                    const std::vector<char*>& resource)
{
    costs[0] = atoi(resource[0]);
    costs[1] = atoi(resource[1]);
    costs[2] = atoi(resource[2]);
    costs[3] = atoi(resource[3]);
    costs[4] = atoi(resource[4]);
    costs[5] = atoi(resource[5]);
    costs[6] = atoi(resource[6]);
}

// COMDAT pairing: bitset<48>::set(pos, bool).
VA_COMPGEN(0x00506780, 0x60, BITSET_SET, Bitset48)
