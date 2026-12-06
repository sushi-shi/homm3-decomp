#include <algorithm>
#include <stdlib.h>
#include <string.h>

#include "town.h"

#include "advmgr.h"
#include "creaturetype.h"
#include "cursor.h"
#include "events.h"
#include "exec.h"
#include "game.h"
#include "herospec.h"
#include "kb.h"
#include "mapcell.h"
#include "misc.h"
#include "packed_bits.h"
#include "philai.h"
#include "resourcemanager.h"
#include "terrain.h"
#include "textresource.h"
#include "townmgr.h"

type_horde_effect town::const_horde_effects[kNumTownTypes][4] = {
    { { eCreatureGriffin, 3, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 } },
    { { eCreatureDwarf, 4, 0 }, { eCreatureNone, 0, 0 }, { eCreatureDendroidGuard, 2, 0 }, { eCreatureNone, 0, 0 } },
    { { eCreatureStoneGargoyle, 4, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 } },
    { { eCreatureImp, 8, 0 }, { eCreatureNone, 0, 0 }, { eCreatureHellHound, 3, 0 }, { eCreatureNone, 0, 0 } },
    { { eCreatureSkeleton, 6, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 } },
    { { eCreatureTroglodyte, 7, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 } },
    { { eCreatureGoblin, 8, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 } },
    { { eCreatureGnoll, 6, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 } },
    { { eCreaturePixie, 10, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 }, { eCreatureNone, 0, 0 } }
};
int g_eventBuildingIds[kNumTownTypes][TOWN_EVENT_BUILDING_SLOTS] = {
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
const type_building_id g_hordeBuildings[TOWN_HORDE_SLOTS] = { type_building_id(18), type_building_id(19), type_building_id(24), type_building_id(25) };

int bEnteringTown = 0;

__int64 town::included_buildings[kNumTownTypes][MAX_BUILDING_TYPE];

// The saved-game town name became a length-prefixed string at save
// version 25; before it, thirteen fixed bytes.
const int g_saveVersionTownNameString = 25;
const int g_townNameFixedLength = 13;

// Every offset the body touches is already in town.h. The modern name length
// comes from the little-endian value reader.
int town::load(TAbstractFile* infile, int saveVersion)
{
    int count;
    char char_buffer;
    unsigned char uchar_buffer;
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

    if (town_army.load(infile) < 0)
        return -1;

    garrisonHero = loadHeroId(infile, saveVersion);
    occupyingHero = loadHeroId(infile, saveVersion);

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    mageLevel = char_buffer;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    bIsGrouped = char_buffer;

    if (saveVersion >= g_saveVersionTownNameString) {
        unsigned short nameLength = readLittleEndianValue<unsigned short>(infile);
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
    for (int spell = 0; spell < kNumSpells; ++spell) {
        SpellDisabledMask[spell] =
            (inBuf[spell / 8] & (1 << (spell % 8))) != 0;
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    ManaVortexFull = char_buffer & 1;
    pond_amount = (char_buffer >> 1) & 7;
    pond_resource = char_buffer >> 4;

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
int town::save(TAbstractFile* outfile)
{
    char char_buffer;
    char posBuffer;
    unsigned char spellBuf[kNumSpells];

    char_buffer = id;
    if (outfile->write(&char_buffer, sizeof(char_buffer))
        < sizeof(char_buffer))
        return -1;
    char_buffer = playerOwner;
    if (outfile->write(&char_buffer, sizeof(char_buffer))
        < sizeof(char_buffer))
        return -1;
    char_buffer = builtThisTurn;
    if (outfile->write(&char_buffer, sizeof(char_buffer))
        < sizeof(char_buffer))
        return -1;
    char_buffer = threatening_heroes;
    if (outfile->write(&char_buffer, sizeof(char_buffer))
        < sizeof(char_buffer))
        return -1;
    char_buffer = townType;
    if (outfile->write(&char_buffer, sizeof(char_buffer))
        < sizeof(char_buffer))
        return -1;
    posBuffer = mapX;
    if (outfile->write(&posBuffer, sizeof(posBuffer))
        < sizeof(posBuffer))
        return -1;
    posBuffer = mapY;
    if (outfile->write(&posBuffer, sizeof(posBuffer))
        < sizeof(posBuffer))
        return -1;
    posBuffer = mapZ;
    if (outfile->write(&posBuffer, sizeof(posBuffer))
        < sizeof(posBuffer))
        return -1;
    posBuffer = boatX;
    if (outfile->write(&posBuffer, sizeof(posBuffer))
        < sizeof(posBuffer))
        return -1;
    posBuffer = boatY;
    if (outfile->write(&posBuffer, sizeof(posBuffer))
        < sizeof(posBuffer))
        return -1;

    if (town_army.save(outfile) < 0)
        return -1;

    char_buffer = garrisonHero;
    if (outfile->write(&char_buffer, sizeof(char_buffer))
        < sizeof(char_buffer))
        return -1;
    char_buffer = occupyingHero;
    if (outfile->write(&char_buffer, sizeof(char_buffer))
        < sizeof(char_buffer))
        return -1;
    char_buffer = mageLevel;
    if (outfile->write(&char_buffer, sizeof(char_buffer))
        < sizeof(char_buffer))
        return -1;
    char_buffer = bIsGrouped;
    if (outfile->write(&char_buffer, sizeof(char_buffer))
        < sizeof(char_buffer))
        return -1;

    unsigned short nameLength = cName.size();
    outfile->write(&nameLength, sizeof(nameLength));
    outfile->write(cName.c_str(), cName.size());

    if (outfile->write(population, sizeof(population)) < sizeof(population))
        return -1;
    outfile->write(generator_bonus, sizeof(generator_bonus));
    if (outfile->write(maxTownSpellAvailable, sizeof(maxTownSpellAvailable))
        < sizeof(maxTownSpellAvailable))
        return -1;
    if (outfile->write(&populationMask, sizeof(populationMask)) < sizeof(populationMask))
        return -1;
    if (outfile->write(&full_building_mask, sizeof(full_building_mask)) < sizeof(full_building_mask))
        return -1;
    if (outfile->write(&legal_buildings, sizeof(legal_buildings)) < sizeof(legal_buildings))
        return -1;
    if (outfile->write(townSpells, sizeof(townSpells))
        < sizeof(townSpells))
        return -1;

    memset(spellBuf, 0, sizeof(spellBuf));
    for (int spell = 0; spell < kNumSpells; ++spell) {
        if (SpellDisabledMask[spell])
            spellBuf[spell / 8] |= 1 << (spell % 8);
    }
    if (outfile->write(spellBuf, sizeof(spellBuf)) < sizeof(spellBuf))
        return -1;

    char_buffer = static_cast<char>(
        (((pond_resource & 7) << 3 | (pond_amount & 7)) << 1) | ManaVortexFull);
    if (outfile->write(&char_buffer, sizeof(char_buffer))
        < sizeof(char_buffer))
        return -1;

    if (outfile->write(&summoningType, sizeof(summoningType))
        < sizeof(summoningType))
        return -1;
    if (outfile->write(&summoningPopulation, sizeof(summoningPopulation))
        < sizeof(summoningPopulation))
        return -1;
    return 0;
}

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

void town::SetSummoningGenerator()
{
    std::vector<int> generators;
    generator thisGenerator;
    int i;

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

    if (creatureCount) {
        int selectedCreature = rand() % creatureCount;
        for (i = 0; i < 4; ++i) {
            if (thisGenerator.type[i] != eCreatureNone
                && selectedCreature-- == 0)
                break;
        }
        summoningType = thisGenerator.type[i];
        summoningPopulation =
            akCreatureTypeTraits[summoningType].growthRate;
    }
}

// The bitset proxy is compared with zero rather than negated.
void town::ApplySpecialBuildingEffect(hero* townHero)
{
    if (townType == TOWN_DUNGEON && ManaVortexFull
        && HasBuilding(EXTRA_0_ID, false)) {
        int maxMana = townHero->GetMaxMana() * 2;
        if (townHero->mana < maxMana) {
            if (gpGame->IsLocalHuman(playerOwner))
                NormalDialog((*GameText)[GENERAL_TEXT_MANA_VORTEX_VISIT], // Mana Vortex
                             NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                             -1, 0);
            townHero->mana = static_cast<short>(maxMana);
            ManaVortexFull = 0;
        }
    }

    if (townType == TOWN_CASTLE && HasBuilding(EXTRA_0_ID, false)
        && !(townHero->flags & hero::HERO_FLAG_VISITED_STABLES)) {
        townHero->flags |= hero::HERO_FLAG_VISITED_STABLES;
        townHero->maxMobility += stables_bonus;
        townHero->currMobility += stables_bonus;
        if (gpGame->IsLocalHuman(townHero->playerOwner))
            NormalDialog((*GameText)[GENERAL_TEXT_STABLES_VISIT], // Stables
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
    }

    if (townType == TOWN_TOWER && HasBuilding(EXTRA_2_ID, false)
        && townHero->TownSpecialGrantedMask[id] == 0) {
        townHero->TownSpecialGrantedMask[id] = true;
        townHero->AdjustPrimarySkill(ePriSkillKnowledge, 1);
        if (gpGame->IsLocalHuman(townHero->playerOwner))
            NormalDialog(
                (*GameText)[GENERAL_TEXT_WALL_OF_KNOWLEDGE_VISIT], // Wall of Knowledge
                NORMAL_DIALOG_DEFAULT, -1, -1, RES_PRIMARY_SKILL_KNOWLEDGE, 1,
                -1, 0, -1, 0, -1, 0);
    }

    if (townType == TOWN_INFERNO && HasBuilding(EXTRA_2_ID, false)
        && townHero->TownSpecialGrantedMask[id] == 0) {
        townHero->TownSpecialGrantedMask[id] = true;
        townHero->AdjustPrimarySkill(ePriSkillPower, 1);
        if (gpGame->IsLocalHuman(townHero->playerOwner))
            NormalDialog(
                (*GameText)[GENERAL_TEXT_ORDER_OF_FIRE_VISIT], // Order of Fire
                NORMAL_DIALOG_DEFAULT, -1, -1, RES_PRIMARY_SKILL_POWER, 1,
                -1, 0, -1, 0, -1, 0);
    }

    if (townType == TOWN_DUNGEON && HasBuilding(EXTRA_2_ID, false)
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

    if (townType == TOWN_STRONGHOLD && HasBuilding(EXTRA_2_ID, false)
        && townHero->TownSpecialGrantedMask[id] == 0) {
        if (gpGame->IsLocalHuman(townHero->playerOwner))
            NormalDialog(
                (*GameText)[GENERAL_TEXT_HALL_OF_VALHALLA_VISIT], // Hall of Valhalla
                NORMAL_DIALOG_DEFAULT, -1, -1, RES_PRIMARY_SKILL_ATTACK, 1,
                -1, 0, -1, 0, -1, 0);
        townHero->TownSpecialGrantedMask[id] = true;
        townHero->AdjustPrimarySkill(ePriSkillAttack, 1);
    }

    if (townType == TOWN_FORTRESS && HasBuilding(SPECIAL_BUILDING_ID, false)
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

town::town()
{
    townType = 0;
    pond_amount = 0;
    pond_resource = const_no_resource;
    id = 0;
    mapX = 0;
    mapY = 0;
    mapZ = 0;
    occupyingHero = -1;
    populationMask = bitNumber[HALL_VILLAGE_ID];
    full_building_mask = populationMask;
    mageLevel = 0;
    playerOwner = -1;
    garrisonHero = -1;
    int slot;
    for (slot = 0; slot < static_cast<int>(sizeof(town_army.armies) / sizeof(town_army.armies[0])); ++slot)
        town_army.armies[slot] = eCreatureNone;
    summoningType = eCreatureNone;
    builtThisTurn = 0;
    ManaVortexFull = 1;
}

void town::initialize_hordes()
{
    for (short typeIndex = 0; typeIndex < kNumTownTypes; typeIndex++) {
        for (short entry = 0; entry < TOWN_HORDE_SLOTS; entry += 2) {
            type_horde_effect* effect = &const_horde_effects[typeIndex][entry];
            TCreatureType creature = effect->creature;
            type_horde_effect* upgrade = effect + 1;
            short slot;
            for (slot = 0; slot <= TOWN_DWELLING_COUNT; slot++) {
                if (creature == gDwellingType[typeIndex][slot])
                    break;
            }
            if (slot <= TOWN_DWELLING_COUNT) {
                effect->dwelling = slot;
                slot += TOWN_DWELLING_COUNT;
                upgrade->creature = gDwellingType[typeIndex][slot];
                upgrade->dwelling = slot;
                const short* bonus = &effect->bonus;
                upgrade->bonus = *bonus;
            }
        }
    }
}

int town::HasGarrison()
{
    return occupyingHero >= 0 || get_army().HasCreatures();
}

void town::GiveSpells(hero* forceHero) const
{
    if (!forceHero && occupyingHero == -1 && garrisonHero == -1)
        return;

    int heroIndex = 0;
    while (heroIndex < (2 - (forceHero != NULL))) {
        hero* currentHero;
        if (forceHero) {
            currentHero = forceHero;
        } else {
            int heroId;
            if (heroIndex == 0)
                heroId = occupyingHero;
            else
                heroId = garrisonHero;
            currentHero = gpGame->GetHero(heroId);
        }

        if (currentHero) {
            if (currentHero->IsWieldingArtifact(eArtifactSpellbook)) {
                if (HasBuilding(MAGE_GUILD_ID, true)) {
                    if (townType == TOWN_CONFLUX
                        && (HasBuilding(HOLY_GRAIL_ID, true))) {
                        for (int spell = 0; spell < kNumSpells; ++spell) {
                            if (!SpellDisabledMask.test(spell)
                                && akSpellTraits[spell].m_level
                                    < currentHero->get_secondary_skill(
                                        eSecSkillWisdom) + 3
                                && spell != eSpellTitansLightningBolt)
                                currentHero->AddSpell(spell);
                        }
                    } else {
                        for (int level = 0;
                             level < currentHero->get_secondary_skill(
                                         eSecSkillWisdom) + 2
                                 && level <= mageLevel;
                             ++level) {
                            for (int slot = 0;
                                 slot < maxTownSpellAvailable[level]; ++slot)
                                currentHero->AddSpell(
                                    townSpells[level][slot]);
                        }
                    }
                }
            }
        }
        ++heroIndex;
    }
}

void town::View(int bAlreadyFaded)
{
    int threshold = giHighMemBuffer + 0x514;
    bEnteringTown = 1;
    if (threshold > 0xb54)
        gAdvDisposeLevel = 2;
    else if (threshold > 0x320)
        gAdvDisposeLevel = 1;

    gpTownManager->SetTown(this);
    gpExec->CallManager(gpTownManager);

    town* viewedTown = gpTownManager->currTown;
    int heroId = viewedTown->occupyingHero;
    if (heroId != -1) {
        hero* visitingHero = gpGame->GetHero(heroId);
        if (visitingHero->playerOwner == giCurWatchPlayer) {
            gpAdvManager->SetHeroContext(visitingHero->id, 0, false, true);
            gAdvDisposeLevel = 0;
            bEnteringTown = 0;
            return;
        }
    }
    gAdvDisposeLevel = 0;
    bEnteringTown = 0;
}

void town::Deallocate()
{
    playerData* player = &gpGame->player[playerOwner];
    int slot = -1;
    for (int i = 0; i < player->numTowns; i++) {
        if (player->towns[i] == id)
            slot = i;
    }
    for (int j = slot; j < player->numTowns - 1; j++)
        player->towns[j] = player->towns[j + 1];
    player->towns[player->numTowns - 1] = -1;
    if (player->currTown == id)
        player->currTown = -1;
    player->numTowns--;
    gpAdvManager->advWindow->UpdateTownLocators(0, true, true);
    gpGame->townPool[id].playerOwner = -1;
    playerOwner = -1;
}

void town::remove_garrison_hero()
{
    if (garrisonHero < 0)
        return;
    hero* pGarrisonHero = gpGame->GetHero(garrisonHero);
    int player = playerOwner;
    occupyingHero = garrisonHero;
    garrisonHero = -1;
    PlaceInMap(pGarrisonHero->id, player, false);
}

void town::SwapHeroes()
{
    town* currentTown = this;
    hero* pGarrisonHero = gpGame->GetHero(currentTown->garrisonHero);
    hero* visitingHero = gpGame->GetHero(currentTown->occupyingHero);

    std::swap(currentTown->garrisonHero, currentTown->occupyingHero);

    int rosterIndex = gpCurPlayer->FindHero(visitingHero->id);
    gpGame->record_hide_hero(visitingHero, visitingHero->playerOwner, 0);
    visitingHero->restore_cell();

    {
        CMCHideHero hideHero(visitingHero->id);
        SendMapChange(&hideHero);
    }

    for (int i = rosterIndex; i < gpCurPlayer->numHeroes - 1; ++i)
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

    int player = currentTown->playerOwner;
    currentTown->PlaceInMap(pGarrisonHero->id, player, false);
}

// One function-scope spell index serves both the prohibition pass and the
// weighted draw. A fresh index declared in the slot loop, with or without
// an initializer, keeps the transposed SIB byte.
void town::initialize_spells(const TownExtra* townSetup)
{
    std::bitset<kNumSpells> prohibited;
    int spell;
    for (spell = 0; spell < kNumSpells; ++spell) {
        // Complete builds this mask one bit at a time with set(position,bool).
        prohibited[spell] =
            SpellDisabledMask[spell] || gpGame->m_spellDisabledInfo[spell];
    }

    for (int level = 1; level <= 5; ++level) {
        for (int slot = 0;
             slot < gSpellLimits[level - 1] + 1; ++slot) {
            int totalWeight = 0;
            for (spell = 0; spell < kNumSpells; ++spell) {
                if (!prohibited[spell]
                    && akSpellTraits[spell].m_level == level) {
                    totalWeight +=
                        akSpellTraits[spell].m_townGetsItChance[townType];
                    if (townSetup->m_fixedSpells[spell]) {
                        townSpells[level - 1][slot] =
                            static_cast<SpellID>(spell);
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
            int roll = Random(1, totalWeight);
            for (spell = 0; spell < kNumSpells; ++spell) {
                if (!prohibited[spell]
                    && akSpellTraits[spell].m_level == level) {
                    roll -= akSpellTraits[spell].m_townGetsItChance[townType];
                    if (roll <= 0)
                        break;
                }
            }
            townSpells[level - 1][slot] =
                static_cast<SpellID>(spell);
            prohibited[spell] = true;
        }
    }

    int guildLevel;
    for (guildLevel = 5; guildLevel > 0; --guildLevel) {
        if (HasBuilding(guildLevel - 1, false))
            break;
    }
    mageLevel = static_cast<signed char>(guildLevel);
    set_spells_available();
}

void town::set_spells_available()
{
    memset(maxTownSpellAvailable, 0, sizeof(maxTownSpellAvailable));
    for (int level = 1; level <= mageLevel; level++) {
        int count = gSpellLimits[level - 1];
        if (townType == TOWN_TOWER && HasBuilding(EXTRA_1_ID, true))
            count++;
        while (count > 0
               && townSpells[level - 1][count - 1] == eSpellNone)
            count--;
        maxTownSpellAvailable[level - 1] = count;
    }
}

type_building_id town::create_building(type_building_id building)
{
    short dwelling;
    type_building_id built = building;
    populationMask |= bitNumber[building];
    populationMask &= ~included_buildings[townType][building];

    for (int slot = 0; slot < TOWN_HORDE_SLOTS; slot++) {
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
        short slot = building - DWELLING_0_ID;
        population[slot] = akCreatureTypeTraits[gDwellingType[townType][slot]].growthRate;
    }
    if (building >= DWELLING_0_UPG_ID && building <= DWELLING_6_UPG_ID) {
        short slot = building - DWELLING_0_UPG_ID;
        short upgraded = building - DWELLING_0_ID;
        population[upgraded] = population[slot];
        population[slot] = 0;
    }

    if (townType == TOWN_RAMPART || townType == TOWN_NECROPOLIS
        || townType == TOWN_CONFLUX) {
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

void town::destroy_extra_capitol()
{
    if (IsCapitol() && playerOwner >= 0) {
        playerData* player = &gpGame->player[playerOwner];
        int townCount = player->numTowns;

        for (int slot = 0; slot < townCount; ++slot) {
            const signed char& townId = player->towns[slot];
            if (townId != id) {
                town* otherTown = gpGame->GetTown(townId);
                if (otherTown->IsCapitol()) {
                    populationMask &= ~bitNumber[HALL_CAPITOL_ID];
                    populationMask |= bitNumber[HALL_CITY_ID];
                    full_building_mask &= ~bitNumber[HALL_CAPITOL_ID];

                    NewmapCell* cell =
                        gpGame->worldMap.cell(mapX, mapY, mapZ);
                    gpGame->ConvertObject(cell);
                    break;
                }
            }
        }
    }
}

type_building_id town::BuildBuilding(int buildingId,
                                     bool SetBuiltFlag,
                                     bool apply_special_effect)
{
    type_building_id built;
    bool hadFort = IsCastle();
    bool hadCapitol = IsCapitol();
    built = create_building(type_building_id(buildingId));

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
    if (townType == TOWN_TOWER && buildingId == EXTRA_1_ID)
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

    if (townType == TOWN_TOWER) {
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

    if (garrisonHero != -1 && apply_special_effect) {
        hero* pGarrisonHero = gpGame->GetHero(garrisonHero);
        ApplySpecialBuildingEffect(pGarrisonHero);
    }
    if (occupyingHero != -1 && apply_special_effect) {
        hero* visitingHero = gpGame->GetHero(occupyingHero);
        ApplySpecialBuildingEffect(visitingHero);
    }
    return built;
}

void town::update_shipyard()
{
    if (HasBuilding(DOCK_ID, true)) {
        type_point point(boatX, boatY, mapZ);

        NewmapCell* cell = gpGame->get_cell(point);
        if (!cell->is_trigger
            || (cell->type != BOAT && cell->type != HERO)) {
            if (HasBuilding(DOCK_WITH_BOAT_ID, false)) {
                populationMask &= ~bitNumber[DOCK_WITH_BOAT_ID];
                update_full_building_mask();
            }
        } else if (!(HasBuilding(DOCK_WITH_BOAT_ID, true))) {
            create_building(DOCK_WITH_BOAT_ID);
            return;
        }
    }
}

bool town::buy_building(type_building_id building)
{
    if (playerOwner < 0)
        return false;
    if (!can_build(building))
        return false;
    int* costs = get_build_cost_array(building);
    playerData* player = &gpGame->player[playerOwner];
    if (!player->IsHuman()) {
        tradePlayerResources(playerOwner, costs, 1);
        if (builtThisTurn)
            return false;
    }
    for (int resource = 0; resource < NUM_RESOURCES; resource++) {
        if (player->resources[resource] < costs[resource])
            return false;
    }
    for (int paid = 0; paid < NUM_RESOURCES; paid++)
        player->resources[paid] -= costs[paid];
    BuildBuilding(building, true, true);
    return true;
}

bool town::CanBuildDock() const
{
    return boatX != TOWN_DOCK_SITE_NONE;
}

void town::CalcNumLevelArchers(int* numArchers, int* archerLevel)
{
    *archerLevel = 10;
    int level = 4;
    for (int building = 0; building < MAX_BUILDING_TYPE; building++) {
        if (is_legal_building(type_building_id(building))
                && HasBuilding(building, false))
            level++;
    }
    *numArchers = level;
}

long town::get_castle_growth_bonus(TCreatureType creature) const
{
    return HasBuilding(CASTLE_CASTLE_ID, false)
        ? akCreatureTypeTraits[creature].growthRate
        : HasBuilding(CASTLE_CITADEL_ID, false)
            ? akCreatureTypeTraits[creature].growthRate / 2 : 0;
}

short town::get_gold_income(bool include_silo) const
{
    short income = 500;
    if (HasBuilding(HALL_TOWN_ID, false))
        income = 1000;
    if (HasBuilding(HALL_CITY_ID, false))
        income = 2000;
    if (IsCapitol())
        income = 4000;
    if (include_silo && HasBuilding(MARKETPLACE_SILO_ID, false))
        income += get_silo_income()[GOLD];
    if (HasBuilding(HOLY_GRAIL_ID, true))
        income += 5000;
    return income;
}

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

long town::getAssembledLegionBonus(long dwelling) const
{
    long bonus = 0;
    if (playerOwner >= 0 && gpGame->player[playerOwner].hasGivenArtifact(eArtifactStatueOfLegion)) {
        TCreatureType creature = gDwellingType[townType][dwelling];
        long growth = akCreatureTypeTraits[creature].growthRate;
        bonus = get_castle_growth_bonus(creature);
        bonus += growth;
        bonus /= 2;
    }
    return bonus;
}

// Complete checks wielded Legion artifacts in the tier cases.
long town::get_legion_bonus(long dwelling) const
{
    game* currentGame = gpGame;
    long level = dwelling % TOWN_DWELLING_COUNT + 1;
    hero* pGarrisonHero = NULL;
    hero* visitingHero = NULL;
    int bonus = 0;

    if (garrisonHero >= 0)
        pGarrisonHero = currentGame->GetHero(garrisonHero);

    if (occupyingHero >= 0) {
        visitingHero = currentGame->GetHero(occupyingHero);
    } else {
        NewmapCell* cell = currentGame->get_cell(get_location());
        if (cell->type == HERO)
            visitingHero = currentGame->GetHero(cell->extraInfo);
    }

    switch (level) {
    case TOWN_DWELLING_TIER_2:
        if (visitingHero)
            bonus = 5 * visitingHero->IsWieldingArtifact(eArtifactLegsOfLegion);
        if (pGarrisonHero)
            bonus += 5 * pGarrisonHero->IsWieldingArtifact(eArtifactLegsOfLegion);
        break;
    case TOWN_DWELLING_TIER_3:
        if (visitingHero)
            bonus = 4 * visitingHero->IsWieldingArtifact(eArtifactHipsOfLegion);
        if (pGarrisonHero)
            bonus += 4 * pGarrisonHero->IsWieldingArtifact(eArtifactHipsOfLegion);
        break;
    case TOWN_DWELLING_TIER_4:
        if (visitingHero)
            bonus = 3 * visitingHero->IsWieldingArtifact(eArtifactTorsoOfLegion);
        if (pGarrisonHero)
            bonus += 3 * pGarrisonHero->IsWieldingArtifact(eArtifactTorsoOfLegion);
        break;
    case TOWN_DWELLING_TIER_5:
        if (visitingHero)
            bonus = 2 * visitingHero->IsWieldingArtifact(eArtifactArmsOfLegion);
        if (pGarrisonHero)
            bonus += 2 * pGarrisonHero->IsWieldingArtifact(eArtifactArmsOfLegion);
        break;
    case TOWN_DWELLING_TIER_6:
        if (visitingHero)
            bonus = visitingHero->IsWieldingArtifact(eArtifactHeadOfLegion);
        if (pGarrisonHero)
            bonus += pGarrisonHero->IsWieldingArtifact(eArtifactHeadOfLegion);
        break;
    }
    return bonus;
}

// Complete applies castle growth before Legion bonuses.
//
// The generator-bonus term reads the member directly:
short town::get_growth_rate(short dwelling) const
{
    long dwellingIndex = dwelling;
    if (!HasBuilding(DWELLING_0_ID + dwellingIndex, true))
        return 0;
    if (dwelling < TOWN_DWELLING_COUNT
        && HasBuilding(DWELLING_0_UPG_ID + dwellingIndex, true))
        return 0;

    TCreatureType creature = gDwellingType[townType][dwellingIndex];
    short growth = akCreatureTypeTraits[creature].growthRate;
    growth += get_castle_growth_bonus(creature);

    if (playerOwner >= 0) {
        growth += getAssembledLegionBonus(dwellingIndex);
        growth += get_legion_bonus(dwellingIndex);
    }

    for (short slot = 0; slot < TOWN_HORDE_SLOTS; slot++) {
        if (HasBuilding(g_hordeBuildings[slot], true)
            && const_horde_effects[townType][slot].dwelling == dwelling) {
            growth += const_horde_effects[townType][slot].bonus;
            break;
        }
    }

    growth += generator_bonus[dwellingIndex];
    if (HasBuilding(HOLY_GRAIL_ID, true))
        growth += growth / 2;
    return growth;
}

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

static void show_building_rewards(const town* this_town,
                           std::vector<type_dialog_resource>& rewards);
static void show_creature_rewards(const town* this_town,
                           std::vector<type_dialog_resource>& rewards);

static void show_building_rewards(const town* this_town,
                           std::vector<type_dialog_resource>& rewards)
{
    std::string text;
    for (int i = 0; i < rewards.size(); i++) {
        if (i > 0) {
            if (i == rewards.size() - 1)
                text += GameText->GetText(GENERAL_TEXT_LIST_AND);
            else
                text += ", ";
        }
        text += GetBuildingName(this_town->townType, rewards[i].qualifier);
    }
    text = format_string(GameText->GetText(GENERAL_TEXT_EVENT_BUILDINGS_FORMAT),
                         this_town->cName.c_str(), text.c_str());
    if (gpCurPlayer->IsLocalHuman()
        && giCurPlayer == this_town->playerOwner)
        extended_dialog(text.c_str(), rewards, -1, -1, 0);
    rewards.clear();
}

// The first count belongs to the outer sentence; only subsequent rewards
// append a count after their separator. One shared count local. The
// qualifier is the MAKELONG(creature, count) pair GiveBlackBoxReward and
// give_event_reward pack.
static void show_creature_rewards(const town* this_town,
                           std::vector<type_dialog_resource>& rewards)
{
    std::string msg;
    for (int i = 0; i < rewards.size(); i++) {
        long count = HIWORD(rewards[i].qualifier);
        int creature = LOWORD(rewards[i].qualifier);
        if (i > 0) {
            if (i == rewards.size() - 1)
                msg += GameText->GetText(GENERAL_TEXT_LIST_AND);
            else
                msg += ", ";
            msg += format_string("%d ", count);
        }
        msg += GetArmyName(creature, count);
    }
    long firstCount = HIWORD(rewards[0].qualifier);
    msg = format_string(GameText->GetText(GENERAL_TEXT_EVENT_CREATURES_FORMAT),
                         firstCount, msg.c_str(), this_town->cName.c_str());
    if (gpCurPlayer->IsLocalHuman()
        && giCurPlayer == this_town->playerOwner)
        extended_dialog(msg.c_str(), rewards, -1, -1, 0);
    rewards.clear();
}

// Population is updated before writing each reward, and the eight-row dialog
// flush is checked after every dwelling iteration, including a zero-bonus
// one. Complete translates all 44 building IDs despite the legacy event-ID
// table's 41-entry row stride.
void town::give_event_reward(const TTownEvent& thisEvent)
{
    __int64 grantable = 0;
    __int64 mask = get_building_mask();
    int i;
    for (i = 0; i < MAX_BUILDING_TYPE; i++) {
        if (thisEvent.BuildBuildings & bitNumber[i])
            grantable |= bitNumber[g_eventBuildingIds[townType][i]];
    }
    for (i = 0; i < MAX_BUILDING_TYPE; i++) {
        if (gTownEligibleBuildMask[townType] & bitNumber[i]) {
            if (grantable & bitNumber[i])
                mask |= included_buildings[townType][i];
        } else {
            mask |= bitNumber[i];
        }
    }
    if (boatX == TOWN_DOCK_SITE_NONE)
        mask |= bitNumber[DOCK_ID];
    grantable &= ~mask;

    std::vector<type_dialog_resource> rewards;
    type_dialog_resource reward;
    for (i = 0; i < MAX_BUILDING_TYPE; i++) {
        if (grantable & bitNumber[i]) {
            BuildBuilding(i, false, true);
            reward.resource = townType + RES_BUILDING_TT_0;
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
                reward.qualifier = (thisEvent.generatorBonuses[i] << 16)
                    | static_cast<unsigned short>(
                          gDwellingType[townType][i + TOWN_DWELLING_COUNT]);
                rewards.push_back(reward);
            } else if (HasBuilding(DWELLING_0_ID + i, true)) {
                population[i] += thisEvent.generatorBonuses[i];
                reward.resource = RES_MONSTER;
                reward.qualifier = (thisEvent.generatorBonuses[i] << 16)
                    | static_cast<unsigned short>(
                          gDwellingType[townType][i]);
                rewards.push_back(reward);
            }
        }
        if (rewards.size() == TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT)
            show_creature_rewards(this, rewards);
    }
    if (rewards.size() > 0)
        show_creature_rewards(this, rewards);
}

// The shipyard helper is defined later in this source file.
static bool check_shipyard_square(town* current_town, long x, long y);

static void initialize_buildings(town* current_town, const TownExtra* town_setup)
{
    int i;
    memset(current_town->population, 0, sizeof(current_town->population));
    current_town->set_mask(0);
    current_town->create_building(HALL_VILLAGE_ID);

    __int64 disabled_buildings = 0;
    if (gpGame->sMapHeader.m_victoryCondition.Type
            == eVCBuildHolyGrailStruct
        && !gpGame->sMapHeader.m_victoryCondition.IsGrailTarget(current_town))
        disabled_buildings = bitNumber[HOLY_GRAIL_ID];

    current_town->boatX = -1;
    current_town->boatY = -1;
    if (!(gTownEligibleBuildMask[current_town->townType] & bitNumber[DOCK_ID])
        || (!check_shipyard_square(current_town, current_town->mapX - 1,
                                   current_town->mapY + 2)
            && !check_shipyard_square(current_town, current_town->mapX + 1,
                                      current_town->mapY + 2)))
        disabled_buildings |= bitNumber[DOCK_ID];

    if (town_setup->bCustomBuildings) {
        // Editor masks have 41 columns.
        for (i = 0; i < TOWN_EVENT_BUILDING_SLOTS; i++) {
            if (town_setup->BuildingDisabledMask & bitNumber[i])
                disabled_buildings |= bitNumber[
                    g_eventBuildingIds[current_town->townType][i]];
        }
        if (disabled_buildings & bitNumber[HORDE_ID])
            disabled_buildings |= bitNumber[HORDE_UPG_ID];
        if (disabled_buildings & bitNumber[HORDE_2_ID])
            disabled_buildings |= bitNumber[HORDE_2_UPG_ID];
        current_town->set_legal_buildings(disabled_buildings);

        __int64 built_mask = 0;
        for (i = 0; i < TOWN_EVENT_BUILDING_SLOTS; i++) {
            if (town_setup->BuildingBuiltMask & bitNumber[i])
                built_mask |= town::included_buildings[current_town->townType][
                        g_eventBuildingIds[current_town->townType][i]]
                    | bitNumber[g_eventBuildingIds[current_town->townType][i]];
        }
        for (i = 0; i < MAX_BUILDING_TYPE; i++) {
            if ((built_mask & bitNumber[i])
                && !current_town->is_legal_building(type_building_id(i)))
                built_mask &= ~bitNumber[i];
        }
        for (i = 0; i < MAX_BUILDING_TYPE; i++) {
            if (built_mask & bitNumber[i])
                current_town->create_building(type_building_id(i));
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

static void initialize_army(town* current_town, const TownExtra* town_setup)
{
    static long probability[4] = { 33, 33, 20, 13 };

    static long quantity_low[4] = { 8, 5, 3, 1 };

    static long quantity_high[4] = { 15, 7, 5, 3 };

    if (town_setup->bCustomArmies) {
        for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
            current_town->get_army().numTroops[slot] =
                town_setup->townArmy.numTroops[slot];
            if (current_town->get_army().numTroops[slot] > 0) {
                TCreatureType troop = town_setup->townArmy.armies[slot];
                if (troop <= randomBaseCreatureLevel1) {
                    int tier = (randomBaseCreatureLevel1 - troop) / 2;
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
        for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
            current_town->get_army().armies[slot] = eCreatureNone;
            current_town->get_army().numTroops[slot] = 0;
        }
        if (current_town->playerOwner < 0) {
            for (int tier = 0; tier < 4; tier++) {
                if (Random(1, 100) <= probability[tier]) {
                    int creature = gDwellingType[current_town->townType][tier];
                    current_town->get_army().Add(creature,
                        Random(quantity_low[tier], quantity_high[tier]),
                        -1);
                }
            }
        }
    }
}

int g_siloIncome[kNumTownTypes][NUM_RESOURCES] = {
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

static bool check_shipyard_square(town* current_town, long x, long y)
{
    if (x >= 0) {
        if (x < MAP_WIDTH) {
            if (y >= 0) {
                if (y < MAP_HEIGHT) {
                    NewmapCell* cell = gpGame->worldMap.cell(x, y, current_town->mapZ);
                    if (cell->GroundSet == eTerrainWater) {
                        unsigned short flags = cell->cellFlags;
                        if (!(flags & 0x100)) {
                            if (!(flags & 0x1000) || cell->type == BOAT) {
                                current_town->boatX =
                                    static_cast<unsigned char>(x);
                                current_town->boatY =
                                    static_cast<unsigned char>(y);
                                return true;
                            }
                        }
                    }
                }
            }
        }
    }
    return false;
}

// A braced body adds a block that coincides with its statement's scope,
// so neither body is braced. Lines 2087, 2089 and 2090 are the copy, the
// test and the update.
void town::update_full_building_mask()
{
    full_building_mask = populationMask;
    for (int i = 0; i < MAX_BUILDING_TYPE; i++)
        if (HasBuilding(i, false))
            full_building_mask |= included_buildings[townType][i];
}

bool town::can_build(short building_id) const
{
    if (!gpGame->TownAlreadyBuiltOn(id)) {
        if (is_legal_building(type_building_id(building_id))) {
            if (building_id == DOCK_ID)
                return CanBuildDock();
            if (building_id == HALL_CAPITOL_ID)
                return !gpGame->player[playerOwner].HasCapitol();
            char thisTownType = townType;
            __int64 requirements = gHierarchyMask[thisTownType][building_id];
            __int64 building_mask = get_building_mask();
            if (gpGame->is_tutorial && building_id == DWELLING_2_ID
                && thisTownType == TOWN_CASTLE)
                requirements &= ~bitNumber[BLACKSMITH_ID];
            if (!(building_mask & bitNumber[building_id])
                && (building_mask & requirements) == requirements)
                return true;
        }
    }
    return false;
}

bool town::can_ever_build(int building_id) const
{
    if (is_legal_building(type_building_id(building_id))) {
        if (building_id == DOCK_ID)
            return CanBuildDock();
        if (!(building_id == HALL_CAPITOL_ID
              && gpGame->player[playerOwner].HasCapitol())) {
            __int64 requirements = gHierarchyMask[townType][building_id];
            if (((get_building_mask() | legal_buildings) & requirements) == requirements)
                return true;
        }
    }
    return false;
}

__int64 town::get_buildable_mask() const
{
    __int64 activeMask = get_building_mask();
    __int64 mask = 0;
    for (int building = 0; building < MAX_BUILDING_TYPE; building++) {
        __int64 requirements = gHierarchyMask[townType][building];
        if (gpGame->is_tutorial && building == DWELLING_2_ID
            && townType == TOWN_CASTLE)
            requirements &= ~bitNumber[BLACKSMITH_ID];
        if (!(activeMask & bitNumber[building])
            && (activeMask & requirements) == requirements)
            mask |= bitNumber[building];
    }
    mask &= legal_buildings;
    if (!CanBuildDock())
        mask &= ~bitNumber[DOCK_ID];
    if (gpGame->player[playerOwner].HasCapitol())
        mask &= ~bitNumber[HALL_CAPITOL_ID];
    return mask;
}

int* town::get_build_cost_array(type_building_id building) const
{
    if (building < SPECIAL_BUILDING_ID)
        return NeutralBuildingCosts[building];
    if (building < DWELLING_0_ID)
        return SpecialBuildingCosts[townType][building - SPECIAL_BUILDING_ID];
    return DwellingCosts[townType][building - DWELLING_0_ID];
}

void town::get_build_cost(type_building_id building, int* resources) const
{
    memcpy(resources, get_build_cost_array(building),
           NUM_RESOURCES * sizeof(int));
}

short town::get_build_cost(type_building_id building, EGameResource* types,
                         int* amounts) const
{
    short count = 0;
    const int* costs = get_build_cost_array(building);
    memset(amounts, 0, NUM_RESOURCES * sizeof(int));
    for (short resource = 0; resource < NUM_RESOURCES; resource++) {
        if (costs[resource] > 0) {
            types[count] = EGameResource(resource);
            amounts[count++] = costs[resource];
        }
    }
    return count;
}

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

int* town::get_silo_income() const
{
    return g_siloIncome[townType];
}

bool town::is_legal_building(type_building_id building) const
{
    return (bitNumber[building] & legal_buildings) != 0;
}

void town::set_legal_buildings(__int64 disabled_buildings)
{
    legal_buildings = gTownEligibleBuildMask[townType] & ~disabled_buildings;
}

bool town::is_disabled(type_building_id building) const
{
    if (is_legal_building(building))
        return false;
    return (gTownEligibleBuildMask[townType] & bitNumber[building]) != 0;
}

void town::hire(hero* new_hero, long player_id)
{
    playerData* player = &gpGame->player[player_id];
    int recruitSlot;
    int heroId = new_hero->id;
    for (recruitSlot = 0; recruitSlot < 2; recruitSlot++) {
        if (player->recruits[recruitSlot] == heroId)
            break;
    }

    player->resources[GOLD] -= gHeroGoldCost;
    PlaceInMap(heroId, player_id, true);
    GiveSpells(NULL);
    gpGame->replace_recruit(player_id, recruitSlot);
}

void town::PlaceInMap(int hero_id, long player_id, bool reset_flags)
{
    hero* newHero = gpGame->GetHero(hero_id);
    newHero->PlaceInMap(player_id, get_location(), reset_flags);
}

TTerrainType town::GetNativeTerrain() const
{
    return townManager::GetNativeTerrain(townType);
}

const char* town::GetTypeName() const
{
    return townManager::GetTownTypeName(townType);
}

// This ordinary non-const twin returns the same selected army address as the
// const overload.
armyGroup& town::get_army()
{
    if (garrisonHero < 0)
        return town_army;
    return gpGame->GetHero(garrisonHero)->heroArmy;
}

const armyGroup& town::get_army() const
{
    if (garrisonHero < 0)
        return town_army;
    return gpGame->GetHero(garrisonHero)->heroArmy;
}

int town::UpgradedDwellingID(int id)
{
    if (id == HORDE_ID)
        return HORDE_UPG_ID;
    if (id == HORDE_2_ID)
        return HORDE_2_UPG_ID;
    return id + TOWN_DWELLING_COUNT;
}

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

int town::NeutralBuildingCosts[SPECIAL_BUILDING_ID][NUM_RESOURCES];
int town::SpecialBuildingCosts[kNumTownTypes][9][NUM_RESOURCES];
int town::DwellingCosts[kNumTownTypes][TOWN_DWELLING_SLOTS][NUM_RESOURCES];

bool town::InitializeBuildingCostsTables()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        "building.txt");
    if (!sheet)
        return false;

    int row = 2;
    for (int type = 0; type < kNumTownTypes; ++type) {
        row += 2;
        for (int special = 0; special < 9; ++special) {
            InitializeBuildingCosts(SpecialBuildingCosts[type][special],
                                    sheet->GetRow(row));
            ++row;
        }
    }

    row += 3;
    for (int neutral = 0; neutral < SPECIAL_BUILDING_ID; ++neutral) {
        InitializeBuildingCosts(NeutralBuildingCosts[neutral], sheet->GetRow(row));
        ++row;
    }

    row += 2;
    for (int dwellingType = 0; dwellingType < kNumTownTypes; ++dwellingType) {
        row += 2;
        for (int dwelling = 0; dwelling < TOWN_DWELLING_SLOTS; ++dwelling) {
            InitializeBuildingCosts(DwellingCosts[dwellingType][dwelling],
                                    sheet->GetRow(row));
            ++row;
        }
    }

    ResourceManager::Dispose(sheet);
    return true;
}
