#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "era.h"
#include "era_landmarks.h"
#include "era_rule_sites.h"
#include "era_visits.h"
#include "era_before_battle.h"
#include "era_sites.h"
#include "era_creatures.h"
#include "era_changes.h"
#include "era_options.h"
#include "era_skills.h"
#include "era_career.h"
#include "era_repairs.h"
#include "era_dialog.h"
#include "era_generation.h"
#include "era_commanders.h"
#include "era_inventory.h"
#include "era_relics.h"
#include "advmgr.h"
#include "adventuremapwindow.h"
#include "objecttype.h"
#include "textresource.h"
#include "resourcemanager.h"
#include "expansion.h"
#include "philai.h"
#include "soundmgr.h"
#include "events.h"
#include "bridge.h"
#include <strstream>
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

void do_monster_join_dialog(hero* inHero, TCreatureType type, int amount);

namespace Era {
// WoG's buildings stand on the map as Pyramids. Four of its numbers are
// Sphinxes, which ask a riddle.
bool isSphinx(const NewmapCell* cell)
{
    return cell && cell->type == PYRAMID && cell->objectIndex >= 10 && cell->objectIndex <= 13;
}

// These are the object types that the game and WoGify can initialize.
void readLandmarks(NewfullMap& map)
{
    TSpreadsheetResource* rows = ResourceManager::ExpansionSheet("zobjcts.txt");
    if (!rows)
        return;
    const std::string mirror = mirrorTemplate();
    for (int i = 1; i < rows->GetNumberOfRows(); ++i) {
        if (!rows->GetNumberOfColumns(i))
            continue;
        const char* line = rows->GetRow(i)[0];
        int kind, id;
        if (sscanf(line, "%*s %*s %*s %*s %*s %d %d", &kind, &id) != 2 ||
            !((kind == PYRAMID && id > 0 && id < 100) || (kind == GARRISON && (id == 2 || id == 3)) ||
              (kind == CREATURE_GENERATOR_1 && id>=80 && id<=100) ||
              (kind == CREATURE_BANK && id>=11 && id<=20) ||
              (kind == TREASURE_CHEST && id>=1 && id<=10) || (kind == RESOURCE && id == ABANDONED) ||
              // Complete starts with the Centaur's Axe. WoG also places the
              // spellbook (script 78), the Grail and war machines on the map.
              (kind == ARTIFACT && (id == eArtifactSpellbook ||
                  (id >= eArtifactHolyGrail && id <= eArtifactFirstAidTent) ||
                  (id >= 141 && id < kNumArtifactTypes))) ||
              (kind == MONSTER && id>=150 && id<kNumCreatureAndSiegeWeaponTypes)))
            continue;
        if (kind == PYRAMID && id == 66 && !mirror.empty())
            line = mirror.c_str();
        TObjectType object;
        std::istrstream input(line);
        input >> object;
        if (object.getType() == kind && object.getExtra() == id)
            map.m_objectTypeTemplates[kind].push_back(CObjectType(object));
    }
    delete rows;
}

int innateSkill(const hero* who, int skill)
{
    return who->GetStoredPrimarySkill(skill) - equippedBonus(*who,skill);
}

// A battle ends what a cursed chest had in store for it.
void BattlePreparation::restoreBlessing(int side)
{
    Blessing& d = m_blessing[side];
    if (d.id < 0 || d.restored)
        return;
    d.restored = true;
    hero* h = gpGame->GetHero(THeroID(d.id));
    if (!h || h->id != d.id || (h->playerOwner >= 0 && h->playerOwner != d.owner))
        return;
    if (handles(onChestCurse))
        store(ChestHex, d.id, 0);
}

// HE:C2 of the original. A stack that finds no room asks a human what to give
// up; a computer player gives up what it values least.
void joinArmy(hero* who, int type, int count, bool human)
{
    if (who->heroArmy.Add(TCreatureType(type), count, -1))
        return;
    if (human)
        do_monster_join_dialog(who, TCreatureType(type), count);
    else
        AI_join_decision(who, TCreatureType(type), short(count > SHRT_MAX ? SHRT_MAX : count));
}

int cachedMithril(const NewmapCell* cell)
{
    if (!cell || cell->object_type_index < 0)
        return 0;
    if (cell->type != CAMPFIRE &&
        (cell->type != RESOURCE || (cell->objectIndex != CRYSTAL && cell->objectIndex != 7)))
        return 0;
    return read(MithrilCache, cell->object_type_index);
}

// A hand-placed 79/7 keeps its original quantity and custom guardians
// if option 170 did not replace it. The disabled branch at 0x705F7F
// draws mercury through gems, exchanging an ore result for sulfur.
bool prepareResourcePile(NewmapCell* cell)
{
    if (cell->objectIndex != 7 || !plugins())
        return unsigned(cell->objectIndex) < NUM_RESOURCES;
    if (!hasMithril()) {
        // The Living Skull can leave bars even when this option is off.
        // On a crystal roll the old cache must not turn them back into bars.
        if (cachedMithril(cell))
            store(MithrilCache, cell->object_type_index, 0);
        const int resource = Random(MERCURY, GEMS);
        cell->objectIndex = resource == ORE ? SULFUR : resource;
        return true;
    }
    if (cell->object_type_index < 0)
        return false;
    if (!cachedMithril(cell))
        store(MithrilCache, cell->object_type_index, cell->custom_resource_info.qty);
    return cachedMithril(cell) > 0;
}

// A converted pile has a cache entry. The pickup and its replay expose the
// native subtype after the cache has been paid out. Neither should use
// subtype 7 as an index into Complete's seven resource names or icons.
bool isMithrilPile(const NewmapCell* cell)
{
    return cell && cell->type == RESOURCE && ((cell->objectIndex == 7 && plugins()) || cachedMithril(cell));
}

// The reference observer still supplies a historical map base with "cells".
i32 g_mapInMemory = 0;

// Use the scenario's price and leave room for the route search's percentage multipliers.
i32 mithrilWorth(const NewmapCell* cell, const double* weights, i32 fight)
{
    int bars = cachedMithril(cell);
    double price = mithrilValue() * weights[GOLD];
    if (cell->type == RESOURCE && cell->objectIndex == 7) {
        if (!bars)
            bars = cell->custom_resource_info.qty;
        if (!hasMithril()) {
            // The visit draws one of five resources and turns ore into sulfur.
            price = (weights[MERCURY] + 2 * weights[SULFUR] + weights[CRYSTAL] + weights[GEMS]) / 5;
        }
    }
    const int gold = cell->type == CAMPFIRE ? cell->GetCampfireSize() * CAMPFIRE_GOLD_PER_RESOURCE : 0;
    const double value = fight + bars * price + gold * weights[GOLD];
    return value > INT_MAX / 100 ? INT_MAX / 100 : i32(value);
}

// Returns the bars the hero found, zero for a pile or a fire without Mithril.
int takeMithril(hero* who, NewmapCell* cell)
{
    int amount = cachedMithril(cell);
    if (amount <= 0 || !who || unsigned(who->playerOwner) >= kNumPlayers)
        return 0;
    int balance = read(Mithril,who->playerOwner);
    store(Mithril,who->playerOwner,balance > INT_MAX-amount ? INT_MAX : balance+amount);
    store(MithrilCache,cell->object_type_index,0);
    // EraseObj records the original kind for the replay before clearing
    // the square. A fire packs the kind below its quantity. A second
    // object uncovered by the pickup will supply its own subtype.
    if (cell->type == RESOURCE)
        cell->objectIndex = 7;
    else if (cell->type == CAMPFIRE)
        cell->extraInfo = (cell->extraInfo & ~15) | 7;
    return amount;
}

// The map has 144 bans. Above that the reference accidentally reads
// player knowledge flags. Only explicit extra bans survive save and load.
bool visitArtifactBan(int id)
{
    if (unsigned(id) >= kNumArtifactTypes)
        return false;
    if (id < kNumArtifacts)
        return gpGame->reservedArtifactInfo[id];
    const unsigned kind = unsigned(id) - FirstExtraBan;
    return kind < ExtraBanCount && (unsigned(read(ArtifactBans, 0)) & (1u << kind)) != 0;
}
}
