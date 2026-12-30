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
#include "era_garrison.h"
#include "era_landmarks.h"
#include "era_sites.h"
#include "era_creatures.h"
#include "era_changes.h"
#include "era_skills.h"
#include "era_repairs.h"
#include "era_generation.h"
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
// WoG's buildings stand on the map as Pyramids of kinds above 0. Four of them
// are Sphinxes, which ask a riddle.
enum { LandmarkKinds = 100 };
// The kinds of chests that WoG adds. The last four are the Power Stones.
enum { FirstChest = 1, LastChest = 10 };
// The bits of a campfire that hold its resource.
enum { CampfireResource = 15 };

bool isSphinx(const NewmapCell* cell)
{
    return cell && cell->type == PYRAMID && cell->objectIndex >= CatalogLandmarkFirstSphinx && cell->objectIndex <= CatalogLandmarkFourthSphinx;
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
            !((kind == PYRAMID && id > 0 && id < LandmarkKinds) || (kind == GARRISON && (id == UprightGate || id == UprightAntiMagicGate)) ||
              (kind == CREATURE_GENERATOR_1 && id>=CatalogDwellingSupremeArchangel && id<=CatalogDwellingDracolich) ||
              (kind == CREATURE_BANK && id>=CatalogBankHuntingLodge && id<=CatalogBankGrotto) ||
              (kind == TREASURE_CHEST && id>=FirstChest && id<=LastChest) || (kind == RESOURCE && id == ABANDONED) ||
              // Complete starts with the Centaur's Axe. WoG also places the
              // spellbook (script 78), the Grail and war machines on the map.
              (kind == ARTIFACT && (id == eArtifactSpellbook ||
                  (id >= eArtifactHolyGrail && id <= eArtifactFirstAidTent) ||
                  (id >= eArtifactDiplomatsSuit && id < kNumArtifactTypes))) ||
              (kind == MONSTER && id>=eCreatureSupremeArchangel && id<kNumCreatureAndSiegeWeaponTypes)))
            continue;
        if (kind == PYRAMID && id == CatalogLandmarkMirror && !mirror.empty())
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

int cachedMithril(const NewmapCell* cell)
{
    if (!cell || cell->object_type_index < 0)
        return 0;
    if (cell->type != CAMPFIRE &&
        (cell->type != RESOURCE || (cell->objectIndex != CRYSTAL && cell->objectIndex != CatalogResourceMithril)))
        return 0;
    return read(MithrilCache, cell->object_type_index);
}

// A pile of Mithril that the map's author placed counts its bars when a hero
// has beaten the guards. A rule may put other goods into it then.
bool prepareResourcePile(NewmapCell* cell)
{
    if (cell->objectIndex != CatalogResourceMithril || !plugins())
        return unsigned(cell->objectIndex) < NUM_RESOURCES;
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
    return cell && cell->type == RESOURCE && ((cell->objectIndex == CatalogResourceMithril && plugins()) || cachedMithril(cell));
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
        cell->objectIndex = CatalogResourceMithril;
    else if (cell->type == CAMPFIRE)
        cell->extraInfo = (cell->extraInfo & ~CampfireResource) | CatalogResourceMithril;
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

bool banArtifact(int id)
{
    const unsigned kind = unsigned(id) - FirstExtraBan;
    if (unsigned(id) < kNumArtifacts)
        gpGame->reservedArtifactInfo[id] = gpGame->artifactAllocInfo[id] = true;
    else if (kind < ExtraBanCount)
        store(ArtifactBans, 0, read(ArtifactBans, 0) | 1u << kind);
    else
        return false;
    return true;
}
}
