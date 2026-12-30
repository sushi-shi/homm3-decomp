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
#include "cmbtmgr.h"
#include "era_lang.h"
#include "misc.h"
#include "era_profile.h"
#include "era_window.h"
#include "era_rules.h"
#include "era_rule_host.h"
#include "bridge.h"
#include <map>
#include <limits.h>
#include <stdio.h>
#include <string.h>

std::string getArmyHelpText(const armyGroup* source, bool showFullList);

namespace Era {

enum { NoBank = -1 };   // no kind of creature bank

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
    return showBox(box) == CatalogFlagYes;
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

static void askGuards(std::string question, const armyGroup* guards, bool list, bool pictures)
{
    if (guards && list) {
        question += "\n\n";
        question += getArmyHelpText(guards, true);
    }
    if (guards && pictures)
        askWithPictures(question.c_str(), *guards);
    else
        NormalDialog(question.c_str(), NORMAL_DIALOG_YESNO);
}

bool askBank(const NewmapCell& cell, const char* text)
{
    askGuards(bankMessage(cell,BankChallenge,text), running() ? &cell.get_creature_bank().guards : NULL,
              setting(World::SettingBankGuardList) != 0,
              setting(World::SettingBankPictures) != 0);
    return gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT;
}

bool askLair(const char* text, const armyGroup& guards, bool empty)
{
    const bool pictures = running() && setting(World::SettingLairPictures);
    if (empty && pictures)
        return true;
    askGuards(text, &guards, false, pictures);
    return gpWindowManager->dialogReturn != DIALOG_RETURN_DECLINE;
}

static int cell(const std::string& path, int missing = 0)
{
    const char* text = menuContent(path);
    return text && *text ? atoi(text) : missing;
}

static std::string at(const std::string& path, int number)
{
    char part[16];
    sprintf(part, ".%d", number);
    return path + part;
}

// The hexes of one side. A bank without its own keeps the game's.
static void readPlaces(int* places, const std::string& path)
{
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        places[i] = cell(at(path, i), places[i]);
}

// The creatures of the places in turn: with two of them the first guards the
// places 0, 2, 4 and 6.
static TCreatureType guardOf(const std::string& guards, int place)
{
    int kinds = 1;
    while (menuContent(at(guards, kinds)))
        ++kinds;
    return TCreatureType(cell(at(guards, place % kinds), eCreatureNone));
}

static void readLevel(type_creature_bank_level& row, const std::string& path)
{
    int i;
    row.m_guards.Initialize();
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        row.m_guards.numTroops[i] = cell(at(path + ".counts", i));
        if (row.m_guards.numTroops[i])
            row.m_guards.armies[i] = guardOf(path + ".guards", i);
    }
    row.m_chance = static_cast<i8>(cell(path + ".chance"));
    row.m_upgradeChance = static_cast<i8>(cell(path + ".upgrade"));
    row.m_rewardCreatures = static_cast<i8>(cell(path + ".troops"));
    row.m_treasureArtifacts = static_cast<i8>(cell(path + ".artifacts.0"));
    row.m_minorArtifacts = static_cast<i8>(cell(path + ".artifacts.1"));
    row.m_majorArtifacts = static_cast<i8>(cell(path + ".artifacts.2"));
    row.m_relicArtifacts = static_cast<i8>(cell(path + ".artifacts.3"));
    for (i = 0; i < NUM_RESOURCES; ++i)
        row.m_resources[i] = cell(at(path + ".resources", i));
}

// zcrbank.txt has the counts of its four stacks, but the creatures only by
// their names.
static void nameGuards(type_creature_bank_level& row, const std::string& path)
{
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        const TCreatureType unit = guardOf(path + ".guards", i);
        if (i >= CREATURE_BANK_GUARD_TYPE_COUNT || unit == eCreatureNone)
            row.m_guards.numTroops[i] = 0;
        row.m_guards.armies[i] = row.m_guards.numTroops[i] > 0 ? unit : eCreatureNone;
    }
}

// Whether this game can play the level: a mod may lack one of the creatures.
static bool playable(const type_creature_bank_level& row)
{
    if (row.m_rewardCreatures && !unitAvailable(row.m_rewardCreature))
        return false;
    bool guarded = false;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        const int count = row.m_guards.numTroops[i];
        if (count < 0 || (count && !unitAvailable(row.m_guards.armies[i])))
            return false;
        guarded = guarded || count;
    }
    return guarded || !row.m_chance;
}

// The definitions of the features, see `banks` in era/native/definitions.cpp.
void expansionBank(int kind, type_creature_bank_traits& bank)
{
    const std::string path = at("banks", kind);
    const char* name = menuContent(path + ".name");
    if (name)
        bank.m_name = name;
    // A row without creatures cannot enter the map. An empty title also keeps
    // the unfinished row out of translation.
    if (!menuContent(path) || bank.m_name.empty()) {
        bank.m_name.erase();
        return;
    }
    const bool listed = menuContent(path + ".levels") != NULL;
    int chances = 0;
    bool valid = true;
    for (int i = 0; i < CREATURE_BANK_LEVEL_COUNT; ++i) {
        type_creature_bank_level& row = bank.m_levels[i];
        if (listed)
            readLevel(row, at(path + ".levels", i));
        else
            nameGuards(row, path);
        const int prize = cell(path + ".prize", eCreatureNone);
        if (prize == eCreatureNone)
            row.m_rewardCreatures = 0;
        row.m_rewardCreature = row.m_rewardCreatures ? TCreatureType(prize) : eCreatureNone;
        chances += row.m_chance;
        valid = valid && playable(row);
    }
    if (!valid || chances != 100) {
        report(format_string("The creature bank %d, %s, stays off the map: %s", kind, bank.m_name.c_str(),
                             valid ? "the chances of its levels do not add up to 100"
                                   : "it has no guards, or this game lacks its creatures").c_str());
        bank.m_name.erase();
        return;
    }
    BankFormation& positions = bankFormation(kind);
    positions.isBank = !cell(path + ".open");
    readPlaces(positions.attackers, path + ".attackers");
    readPlaces(positions.defenders, path + ".defenders");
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
        if (unsigned(subtype) < const_creature_bank_types)
            return subtype;
        if (unsigned(subtype) < const_expanded_creature_bank_types && !bankTraits(subtype).m_name.empty())
            return subtype;
        return addedBank(subtype) ? subtype : NoBank;
    }
    if (subtype == 0)
        for (int kind = const_shipwreck_bank; kind <= const_dragon_bank; ++kind)
            if (bankObject(kind) == type)
                return kind;
    return NoBank;
}

// The kind of the bank whose guards fight now.
static int g_fight = NoBank;

BankFight::BankFight(const NewmapCell* cell) : m_previous(g_fight)
{
    g_fight = running() ? bankOf(cell->type, cell->objectIndex) : NoBank;
}

BankFight::~BankFight() { g_fight = m_previous; }
bool BankFight::active() { return g_fight >= 0; }

bool BankFight::surrounded() const
{
    return g_fight < 0 || bankFormation(g_fight).isBank;
}

// The game's ordinary placement is also the starting point for profile
// definitions and map-specific placement overrides.
static const BankFormation g_standard = {
    true, { 57, 61, 90, 93, 96, 125, 129 }, { 15, 185, 172, 2, 100, 87, 8 }
};

struct BankFormations {
    BankFormation rows[const_expanded_creature_bank_types];

    BankFormations()
    {
        for (int i = 0; i < const_expanded_creature_bank_types; ++i)
            rows[i] = g_standard;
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
