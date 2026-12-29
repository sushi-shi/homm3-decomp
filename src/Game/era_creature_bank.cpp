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
#include "era_neutral.h"
#include "cmbtmgr.h"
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

static bool askEncounter(const BankEncounter& e, std::string question, const armyGroup* guards)
{
    BankEncounterResult r = {0};
    if (guards && emit(e,r)) {
        if (e.empty && r.skipEmpty)
            return true;
        if (r.listGuards) {
            question += "\n\n";
            question += getArmyHelpText(guards, true);
        }
        if (r.pictures)
            return askWithPictures(question.c_str(), *guards);
    }
    NormalDialog(question.c_str(), NORMAL_DIALOG_YESNO);
    return e.stage == BankStageLair ? gpWindowManager->dialogReturn != DIALOG_RETURN_DECLINE
                                    : gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT;
}

bool askBank(const NewmapCell& cell, const char* text)
{
    BankEncounter e = {cell.type, cell.objectIndex, guardGrowth(), BankStageChallenge,
                       cell.creature_bank_info.empty != 0};
    return askEncounter(e,bankMessage(cell,BankChallenge,text),running() ? &cell.get_creature_bank().guards : NULL);
}

bool askLair(const char* text, const armyGroup& guards, bool empty, const NewmapCell* source)
{
    BankEncounter e = {source ? source->type : -1, source ? source->objectIndex : -1,
                       guardGrowth(), BankStageLair, empty};
    return askEncounter(e,text,running() ? &guards : NULL);
}

// The spreadsheet supplies the counts. Its creature columns are names,
// so the profile resolves the corresponding types before the map starts.
static void readLevel(BankLevel& out, const type_creature_bank_level& row, bool loaded)
{
    int slot;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        out.guards[slot].unit = eCreatureNone;
        if (loaded && slot < CREATURE_BANK_GUARD_TYPE_COUNT)
            out.guards[slot].count = row.m_guards.numTroops[slot];
    }
    out.rewardUnit = eCreatureNone;
    if (!loaded)
        return;
    out.troops = row.m_rewardCreatures;
    out.chance = row.m_chance;
    out.upgrade = row.m_upgradeChance;
    out.artifacts[0] = row.m_treasureArtifacts;
    out.artifacts[1] = row.m_minorArtifacts;
    out.artifacts[2] = row.m_majorArtifacts;
    out.artifacts[3] = row.m_relicArtifacts;
    for (int i = 0; i < NUM_RESOURCES; ++i)
        out.resources[i] = row.m_resources[i];
}

static bool validDefinition(const BankDefinitionResult& r)
{
    // The two outer columns are not playable. No two positions on
    // either side can occupy the same hex.
    bool occupied[COMBAT_GRID_CELLS] = {false};
    int i;
    for (int side = 0; side < 2; ++side)
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            const int hex = side ? r.defenders[i] : r.attackers[i];
            const int column = hex % COMBAT_GRID_ROW_STRIDE;
            if (unsigned(hex) >= COMBAT_GRID_CELLS || occupied[hex] ||
                column < COMBAT_GRID_FIRST_PLAYABLE_COLUMN || column > COMBAT_GRID_LAST_PLAYABLE_COLUMN)
                return false;
            occupied[hex] = true;
        }

    int weight = 0;
    for (i = 0; i < CREATURE_BANK_LEVEL_COUNT; ++i) {
        const BankLevel& level = r.levels[i];
        if (level.troops && !unitAvailable(level.rewardUnit))
            return false;
        int total = 0;
        for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
            const Gift& guard = level.guards[slot];
            if (guard.unit == eCreatureNone && !guard.count)
                continue;
            if (!unitAvailable(guard.unit) || guard.count <= 0 || total > INT_MAX - guard.count)
                return false;
            total += guard.count;
        }
        if (level.chance && !total)
            return false;
        weight += level.chance;
    }
    return weight == 100;
}

static void installLevel(type_creature_bank_level& row, const BankLevel& level)
{
    row.m_guards.Initialize();
    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        row.m_guards.armies[slot] = TCreatureType(level.guards[slot].unit);
        row.m_guards.numTroops[slot] = level.guards[slot].count;
    }
    row.m_rewardCreature = level.troops ? TCreatureType(level.rewardUnit) : eCreatureNone;
    row.m_rewardCreatures = static_cast<i8>(level.troops);
    row.m_chance = static_cast<i8>(level.chance);
    row.m_upgradeChance = static_cast<i8>(level.upgrade);
    row.m_treasureArtifacts = static_cast<i8>(level.artifacts[0]);
    row.m_minorArtifacts = static_cast<i8>(level.artifacts[1]);
    row.m_majorArtifacts = static_cast<i8>(level.artifacts[2]);
    row.m_relicArtifacts = static_cast<i8>(level.artifacts[3]);
    for (int i = 0; i < NUM_RESOURCES; ++i)
        row.m_resources[i] = level.resources[i];
}

void expansionBank(int kind, type_creature_bank_traits& bank)
{
    BankDefinition e = {kind,!bank.m_name.empty()};
    BankDefinitionResult r = {0};
    BankFormation& positions = bankFormation(kind);
    r.surrounded = positions.isBank;
    int i;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        r.attackers[i] = positions.attackers[i];
        r.defenders[i] = positions.defenders[i];
    }
    for (i = 0; i < CREATURE_BANK_LEVEL_COUNT; ++i)
        readLevel(r.levels[i],bank.m_levels[i],e.named != 0);

    const bool install = queryMenu(e,r) && r.install;
    if (!install || (!e.named && !r.name[0]) || !validDefinition(r)) {
        // A spreadsheet row without creature IDs cannot enter the map.
        // An empty title also keeps the unfinished row out of translation.
        bank.m_name.erase();
        if (install)
            report("Invalid bank definition or combat formation");
        return;
    }
    if (r.name[0])
        bank.m_name = r.name;
    for (i = 0; i < CREATURE_BANK_LEVEL_COUNT; ++i)
        installLevel(bank.m_levels[i],r.levels[i]);
    positions.isBank = r.surrounded != 0;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        positions.attackers[i] = r.attackers[i];
        positions.defenders[i] = r.defenders[i];
    }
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
