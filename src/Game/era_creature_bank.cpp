// Objects_CreatureBanksExtender.era, a plugin of WoG: the texts of the creature
// banks tell who guards them, and there are seven more banks. Their numbers are
// those of "WoG/lang/wog_CreatureBanks.json".
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "armygrp.h"
#include "creaturetype.h"
#include "creature_bank.h"
#include "mapcell.h"
#include "advmgr.h"
#include "resourcemanager.h"
#include "textresource.h"
#include "kb.h"
#include "text.h"
#include "winmgr.h"
#include "era.h"
#include "era_creature_bank.h"
#include "era_creatures.h"
#include "era_lang.h"
#include "misc.h"
#include "era_abyss.h"
#include "era_profile.h"
#include "era_window.h"
#include "bridge.h"
#include <map>
#include <limits.h>
#include <stdio.h>
#include <string.h>

std::string getArmyHelpText(const armyGroup* source, bool showFullList);

namespace Era {

// 0x10009D90: a picture of each kind of guard, equal stacks together, with their
// number in words before the name: "Lots (20-49) of Cyclopes".
static bool askWithPictures(const char* text, const armyGroup& guards)
{
    PictureWords words;
    Box box;
    beginBox(box, BoxQuestion, text);
    box.wide = true;    // the text stands where 0x4F7D20 puts it
    armyGroup left = guards;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        const TCreatureType type = left.armies[i];
        if (type == eCreatureNone)
            continue;
        int count = left.numTroops[i];
        for (int other = i + 1; other < armyGroup::ARMY_GROUP_SLOT_COUNT; ++other)
            if (left.armies[other] == type) {
                count += left.numTroops[other];
                left.armies[other] = eCreatureNone;
            }
        if (!count)
            continue;
        const std::string name = std::string(armyGroup::GetArmySizeName(count, ARMY_SIZE_MONSTER)) + " " +
                                 akCreatureTypeTraits[type].m_plural_name;
        words.add(RES_MONSTER, type, name.c_str());
        boxPicture(box, RES_MONSTER, type);
    }
    return showBox(box) == 1;
}

// Objects_CreatureBanksExtender 0x1000BF90 and 0x1000BA60 copy custom visit
// and plundered messages literally. 0x1000B210 reads a victory format.
std::string bankMessage(const NewmapCell& cell, BankMessage kind, const char* text,
                        const char* guards, const char* reward)
{
    const bool ordinary = cell.type == CREATURE_BANK;
    const char* name = ordinary ? bankTraits(cell.objectIndex).m_name.c_str() : "";
    if (!installed()) {
        if (kind == BankVictory)
            return format_string(text, guards, reward);
        return ordinary ? format_string(text, name) : std::string(text);
    }

    static const char* const keys[] = { "text.visit", "text.plundered", "text.victory" };
    const std::string key = placeKey(cell.type, cell.objectIndex) + "." + keys[kind];
    const char* custom = findModText(key);
    if (custom && key == custom)
        custom = NULL;
    std::string message;
    if (ordinary && (custom || kind != BankPlundered))
        message = std::string("{") + name + "}\n\n";
    if (kind == BankVictory)
        message += fillText(custom ? custom : text, guards, reward);
    else if (custom)
        message += custom;
    else if (ordinary)
        message += fillText(text, name);
    else
        message += text;
    return message;
}

const char* bankSeparator() { return running() ? "\n\n" : "\n"; }

bool askBank(const NewmapCell& cell, const char* text)
{
    std::string question = bankMessage(cell, BankChallenge, text);
    if (running()) {
        const armyGroup& guards = cell.get_creature_bank().guards;
        question += "\n\n";
        question += getArmyHelpText(&guards, true);
        if (moduleSetting("known_sites")>=0)
            return askWithPictures(question.c_str(), guards);
    }
    NormalDialog(question.c_str(), NORMAL_DIALOG_YESNO);
    return gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT;
}

// 0x1000BCD0: pictures without the list in words, and no question any more when
// the guards are gone.
bool askLair(const char* text, const armyGroup& guards, bool empty)
{
    if (running())
        return empty || askWithPictures(text, guards);
    NormalDialog(text, NORMAL_DIALOG_YESNO);
    return gpWindowManager->dialogReturn != DIALOG_RETURN_DECLINE;
}

static void readLevel(GenerationBankState& row, const type_creature_bank_level& source)
{
    row.chance = source.m_chance;
    row.upgrade = source.m_upgradeChance;
    row.rewardUnit = source.m_rewardCreature;
    row.rewardCount = source.m_rewardCreatures;
    row.artifacts[0] = source.m_treasureArtifacts;
    row.artifacts[1] = source.m_minorArtifacts;
    row.artifacts[2] = source.m_majorArtifacts;
    row.artifacts[3] = source.m_relicArtifacts;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        row.units[i] = source.m_guards.armies[i];
        row.counts[i] = source.m_guards.numTroops[i];
    }
    memcpy(row.resources, source.m_resources, sizeof(row.resources));
}

static void writeLevel(type_creature_bank_level& target, const GenerationBankState& row)
{
    target.m_chance = static_cast<signed char>(row.chance);
    target.m_upgradeChance = static_cast<signed char>(row.upgrade);
    target.m_rewardCreature = TCreatureType(row.rewardUnit);
    target.m_rewardCreatures = static_cast<signed char>(row.rewardCount);
    target.m_treasureArtifacts = static_cast<signed char>(row.artifacts[0]);
    target.m_minorArtifacts = static_cast<signed char>(row.artifacts[1]);
    target.m_majorArtifacts = static_cast<signed char>(row.artifacts[2]);
    target.m_relicArtifacts = static_cast<signed char>(row.artifacts[3]);
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        target.m_guards.armies[i] = TCreatureType(row.units[i]);
        target.m_guards.numTroops[i] = row.counts[i];
    }
    memcpy(target.m_resources, row.resources, sizeof(row.resources));
}

// The first pass precedes the creature sheet. The second runs after
// loading it and any property overrides, so replacement troops must
// have real unit records. Preserve existing empty and sparse slots.
static bool validLevel(const GenerationBankState& before, const GenerationBankState& after)
{
    if (before.rewardUnit != after.rewardUnit || before.rewardCount != after.rewardCount) {
        if (after.rewardUnit == eCreatureNone ? after.rewardCount != 0 : !unitAvailable(after.rewardUnit))
            return false;
    }
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (before.units[i] == after.units[i] && before.counts[i] == after.counts[i])
            continue;
        if (after.units[i] == eCreatureNone ? after.counts[i] != 0
                                           : !after.counts[i] || !unitAvailable(after.units[i]))
            return false;
    }
    return true;
}

// The WoG spreadsheet leaves the guard and prize creature columns as
// names. The loader reads its counts. Match the names to native types once,
// before a visit or any random draw. No runtime rule owns the bank table.
static void expansionBank(int kind, type_creature_bank_traits& bank)
{
    if (kind >= const_creature_bank_types && kind < const_wog_creature_bank_types) {
        if (bank.m_name.empty())
            return;
        static const TCreatureType roster[][3] = {
            { eCreatureTreefolk, eCreatureWoodElf, eCreatureNone },
            { eCreatureIronGolem, eCreatureMasterGremlin, eCreatureNone },
            { eCreatureFireMessenger, eCreatureFireMessenger, eCreatureEmissaryOfWar },
            { eCreatureEarthMessenger, eCreatureEarthMessenger, eCreatureEmissaryOfPeace },
            { eCreatureAirMessenger, eCreatureAirMessenger, eCreatureEmissaryOfMana },
            { eCreatureWaterMessenger, eCreatureWaterMessenger, eCreatureEmissaryOfLore },
            { eCreatureVampire, eCreatureNone, eCreatureNosferatu },
            { eCreatureVampire, eCreatureNone, eCreatureNosferatu },
            { eCreatureCaliph, eCreatureNone, eCreatureCaliph },
            { eCreatureHarpyHag, eCreatureEvilEye, eCreatureNone }
        };
        const TCreatureType* row = roster[kind - const_creature_bank_types];
        for (int i = 0; i < CREATURE_BANK_LEVEL_COUNT; ++i) {
            type_creature_bank_level& level = bank.m_levels[i];
            for (int slot = 0; slot < CREATURE_BANK_GUARD_TYPE_COUNT; ++slot)
                level.m_guards.armies[slot] = level.m_guards.numTroops[slot] ? row[slot % 2] : eCreatureNone;
            if (level.m_rewardCreatures)
                level.m_rewardCreature = row[2];
        }
        return;
    }

    // The remaining expansion banks do not have spreadsheet rows. Keep
    // difficulty, placement and loot together. The Black Tower's one
    // dragon occupies slot 1 and must stay there when the army is split.
    struct Variant {
        int count, gold, rare, troops;
        int tier;
    };
    struct Place {
        int kind;
        const char* name;
        TCreatureType unit, prize;
        int first, last, upgrade;
        Variant level[4];
    };
    static const Place places[] = {
        {21, "Beholders' Sanctuary", eCreatureBeholder, eCreatureNone, 0, 4, 50,
            {{10,3000,0,0,1}, {15,5000,0,0,1}, {20,6000,0,0,2}, {30,9000,0,0,3}}},
        {24, "Mansion", eCreatureNosferatu, eCreatureNone, 0, 4, 0,
            {{8,2500,2,0,2}, {12,5000,3,0,2}, {16,7500,4,0,2}, {20,10000,5,0,2}}},
        {25, "Spit", eCreatureBasilisk, eCreatureNone, 0, 3, 0,
            {{4,3000}, {6,4500}, {8,6000}, {12,9000}}},
        {26, "Red Tower", eCreatureFireElemental, eCreatureFirebird, 0, 4, 50,
            {{7,0,0,1}, {14,0,0,2}, {21,0,0,3}, {28,0,0,4}}},
        {27, "Black Tower", eCreatureNone, eCreatureNone, 1, 1, 0,
            {{1,2000,0,0,1}, {1,2250,0,0,1}, {1,3500,0,0,1}, {1,3750,0,0,1}}},
        {28, "Ivory Tower", eCreatureArchMage, eCreatureEnchanter, 0, 4, 0,
            {{7,0,0,3}, {10,0,0,6}, {13,0,0,9}, {16,0,0,12}}},
        {29, "Churchyard", eCreatureZombieLord, eCreatureNone, 0, 5, 0,
            {{15,2500,0,0,1}}},
        {30, "Experimental Shop", eCreatureIronGolem, eCreatureLesserTitan, 0, 4, 0,
            {{8,0,0,1}, {16,0,0,2}, {24,0,0,3}, {32,0,0,4}}},
        {31, "Wolf Raider Picket", eCreatureHobgoblinWolfRider, eCreatureCyclops, 0, 4, 0,
            {{10,0,0,4}, {15,0,0,6}, {20,0,0,8}, {30,0,0,12}}}
    };
    static const TCreatureType dragons[] = {
        eCreatureGreenDragon, eCreatureGoldDragon, eCreatureRedDragon, eCreatureBlackDragon
    };
    for (unsigned j = 0; j < sizeof(places) / sizeof(*places); ++j) {
        const Place& p = places[j];
        if (p.kind != kind)
            continue;
        bank.m_name = p.name;
        for (int difficulty = 0; difficulty < CREATURE_BANK_LEVEL_COUNT; ++difficulty) {
            const Variant& v = p.level[difficulty];
            GenerationBankState state = {0};
            state.rewardUnit = v.troops ? p.prize : eCreatureNone;
            state.rewardCount = v.troops;
            state.upgrade = p.upgrade;
            if (v.count)
                state.chance = !p.level[1].count ? 100 : difficulty == 3 ? 10 : 30;
            for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
                state.units[slot] = eCreatureNone;
                if (v.count && slot >= p.first && slot <= p.last) {
                    state.units[slot] = kind == 27 ? dragons[difficulty] : p.unit;
                    state.counts[slot] = v.count;
                }
            }
            if (v.tier)
                state.artifacts[v.tier] = 1;
            state.resources[GOLD] = v.gold;
            state.resources[MERCURY] = state.resources[SULFUR] =
                state.resources[CRYSTAL] = state.resources[GEMS] = v.rare;
            writeLevel(bank.m_levels[difficulty], state);
        }
        return;
    }
}

bool generationBank(int kind, type_creature_bank_traits& bank, bool configured)
{
    if (!menuRevision() && !prepareMenu())
        return false;
    if (ruleProfile()) {
        if (!configured)
            expansionBank(kind, bank);
        return true;
    }
    GenerationBank input = {0};
    input.kind = kind;
    input.loaded = !bank.m_name.empty();
    input.configured = configured;
    int i;
    if (input.loaded)
        for (i = 0; i < CREATURE_BANK_LEVEL_COUNT; ++i)
            readLevel(input.states[i], bank.m_levels[i]);
    GenerationBankResult result = {0};
    if (!queryMenu(input, result))
        return false;
    if (!result.use)
        return true;
    if (configured)
        for (i = 0; i < CREATURE_BANK_LEVEL_COUNT; ++i)
            if (!validLevel(input.states[i], result.states[i])) {
                report("GenerationBank rejected a guard or reward without an available creature");
                return false;
            }
    if (!configured && *result.name)
        bank.m_name = result.name;
    for (i = 0; i < CREATURE_BANK_LEVEL_COUNT; ++i)
        writeLevel(bank.m_levels[i], result.states[i]);
    return true;
}

// CreatureBankData stores the rows between the Dragon Fly Hive
// and the first WoG bank under their map object types.
static const int g_bankObjects[] = { SHIPWRECK, DERELICT_SHIP, SEPULCHER, DRAGON_CITY };

int bankObject(int kind)
{
    if (kind >= const_shipwreck_bank && kind <= const_dragon_bank)
        return g_bankObjects[kind - const_shipwreck_bank];
    return CREATURE_BANK;
}

int bankOf(int type, int subtype)
{
    if (type == CREATURE_BANK) {
        if (unsigned(subtype) < const_expanded_creature_bank_types && subtype != 22 && subtype != 23)
            return subtype;
        return addedBank(subtype) ? subtype : -1;
    }
    if (subtype == 0)
        for (int kind = const_shipwreck_bank; kind <= const_dragon_bank; ++kind)
            if (bankObject(kind) == type)
                return kind;
    return -1;
}

// The kind of the bank whose guards fight now.
static int g_fight = -1;

BankFight::BankFight(const NewmapCell* cell) : m_previous(g_fight)
{
    g_fight = running() ? bankOf(cell->type, cell->objectIndex) : -1;
}

BankFight::~BankFight() { g_fight = m_previous; }
bool BankFight::active() { return g_fight >= 0; }

bool guardingBank() { return g_fight >= 0; }

// "troopPlacement.isBank": the dragon of a Black Tower and the hero's army stand
// at the two edges of the field.
bool BankFight::surrounded() const
{
    return g_fight < 0 || bankFormation(g_fight).isBank;
}

// "troopPlacement.defenders". The hero's army A is that of every bank; the seven
// numbers are the stacks of guards.
//
//    Spit                     Churchyard
//    .......2......4          .3.....4......0
//    ...............          ...............
//    ...............          ...............
//    .....A...A.....          .....A...A.....
//    ...............          ...............
//    .1..A..A..A...0          ....A..A..A...6
//    ...............          ...............
//    .....A...A.....          .....A...A.....
//    ...............          ...............
//    ...............          ...............
//    .6.....3......5          .2.....5......1
static const BankFormation g_standard = {
    true, { 57, 61, 90, 93, 96, 125, 129 }, { 15, 185, 172, 2, 100, 87, 8 }
};

struct BankFormations {
    BankFormation rows[const_expanded_creature_bank_types];

    BankFormations()
    {
        for (int i = 0; i < const_expanded_creature_bank_types; ++i)
            rows[i] = g_standard;
        static const int spit[] = {100, 87, 8, 178, 15, 185, 172};
        static const int churchyard[] = {15, 185, 172, 2, 8, 178, 100};
        memcpy(rows[25].defenders, spit, sizeof(spit));
        memcpy(rows[29].defenders, churchyard, sizeof(churchyard));
        rows[27].isBank = false;
    }
};

BankFormation& bankFormation(int kind)
{
    static BankFormations all;
    if (unsigned(kind) < const_expanded_creature_bank_types)
        return all.rows[kind];
    typedef std::map<int, BankFormation> Formations;
    static Formations extra;
    assert(unsigned(kind) <= SHRT_MAX);
    return extra.insert(Formations::value_type(kind, g_standard)).first->second;
}

int bankHex(int side, int place, bool standard)
{
    const BankFormation& row = !standard && g_fight >= 0 ? bankFormation(g_fight) : g_standard;
    return side == COMBAT_ATTACKER ? row.attackers[place] : row.defenders[place];
}

} // namespace Era
