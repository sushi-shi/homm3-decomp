#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "misc.h"
#include "mapcell.h"
#include "hero.h"
#include "town.h"
#include "resourcemanager.h"
#include "era.h"
#include "era_conversion.h"
#include "era_options.h"
#include "era_rule_host.h"
#include "era_sites.h"
#include "bridge.h"

#include <set>
#include <vector>

namespace Era {

// The template of an object and its picture. WoG objects come from the WoG
// archive. Without it the old object stays, and the log names the new one.
static bool present(int kind, int subtype)
{
    const CObjectType* shape = hasTemplate(kind, subtype) ?
        gpGame->worldMap.get_type(TAdventureObjectType(kind), subtype) : NULL;
    return shape && (shape->m_mapTypeId >= 0 || ResourceManager::PointToSpriteResource(shape->ImageName.c_str()));
}

// A hero hides the object under it.
static bool ofKind(const NewmapCell* c, int kind, int subtype)
{
    return c->is_trigger && c->type == kind && (subtype < 0 || c->objectIndex == subtype);
}

// Walk the map from its last square to its first.
class Backward {
public:
    Backward() : m_x(0), m_y(0), m_z(gpGame->GetNumMapLevels()) {}
    bool find(int kind, int subtype)
    {
        while (step())
            if (ofKind(gpGame->worldMap.cell(m_x, m_y, m_z), kind, subtype))
                return true;
        return false;
    }
    type_point point() const { return type_point(m_x, m_y, m_z); }
private:
    bool step()
    {
        if (--m_x >= 0)
            return true;
        m_x = MAP_WIDTH - 1;
        if (--m_y >= 0)
            return true;
        m_y = MAP_HEIGHT - 1;
        return --m_z >= 0;
    }
    int m_x, m_y, m_z;
};

static int countKind(int kind, int subtype)
{
    int count = 0;
    for (Backward at; at.find(kind, subtype);)
        ++count;
    return count;
}

// Bindings of add-ons can ask for places on a random map. Of every kind of
// source one stays, and so does every third. The generator with the added
// templates has already placed the sites itself.
void scatterSites()
{
    enum { Retained = 1, Limit = 2 };
    const Rules::Api* api = Rules::active();
    if (!api || !generatedMap() || moduleSetting("world_generation") > 0)
        return;
    const int kind[Rules::Placements] = {SEPULCHER, MYSTICAL_GARDEN, CREATURE_BANK, SHRINE1,
                                  TRAINING_GROUNDS, WITCH_HUT, WINDMILL};
    const int subtype[Rules::Placements] = {0, 0, 1, -1, -1, -1, -1};
    for (int k = 0; k < Rules::Placements; ++k) {
        std::set<int> distinct;
        for (unsigned i = 0; i < api->triggerCount; ++i) {
            const Rules::Trigger& t = api->triggers[i];
            if ((t.scatter & (1u << k)) && present(PYRAMID, t.subtype))
                distinct.insert(t.subtype);
        }
        if (distinct.empty())
            continue;
        std::vector<int> choices;
        for (std::set<int>::const_iterator pos = distinct.begin(); pos != distinct.end(); ++pos)
            choices.push_back(*pos);
        // Rotate the first candidate after each successful placement.
        int left = countKind(kind[k], subtype[k]) - Retained;
        unsigned next = unsigned(lastSeed()) % choices.size();
        int changed = 0;
        for (Backward at; left > 0 && at.find(kind[k], subtype[k]); --left) {
            if (changed == Limit) {
                changed = 0;
                continue;
            }
            const type_point point = at.point();
            NewmapCell* cell = gpGame->get_cell(point);
            for (unsigned j = 0; j < choices.size(); ++j) {
                const unsigned pick = (next + j) % choices.size();
                type_point corner;
                if (cell->GroundSet!=eTerrainWater &&
                    fitsSite(*cell,point,PYRAMID,choices[pick],-1,corner,true) &&
                    placeSite(cell,corner,PYRAMID,choices[pick],-1,0)) {
                    next = (pick + 1) % choices.size();
                    ++changed;
                    break;
                }
            }
        }
    }
}

// FixAllDblHeroes (crexpo.cpp 4300, 0x7258DF) runs before the experience
// options are checked. The records of mobile heroes, taverns and town
// occupants can disagree after a change of owner.
static void repairMobileHero(hero& who, THeroID id)
{
    for (int p = 0; p < kNumPlayers; ++p) {
        playerData& player = gpGame->player[p];
        if (gpGame->playerDead[p] || unsigned(player.numHeroes) > playerData::HERO_SLOT_COUNT)
            continue;
        const bool owned = who.playerOwner != NO_PLAYER;
        const bool ours = owned && player.color == who.playerOwner;
        if (owned) {
            for (int offer = 0; offer < playerData::TAVERN_RECRUIT_COUNT; ++offer)
                if (player.recruits[offer] == id)
                    player.recruits[offer] = eHeroNone;
        }
        bool found = false;
        for (int slot = 0; slot < player.numHeroes; ++slot) {
            if (player.heroes[slot] != id)
                continue;
            if (ours && !found) {
                found = true;
                continue;
            }
            for (int i = slot + 1; i < player.numHeroes; ++i)
                player.heroes[i - 1] = player.heroes[i];
            player.heroes[--player.numHeroes] = eHeroNone;
            --slot;
            if (!owned || ours)
                who.restore_cell();
        }
        if (!ours || found)
            continue;
        // A garrison hero belongs to a town. Keep checking later seats
        // for stale mobile entries and tavern offers for this hero.
        for (int cityIndex = 0; cityIndex < gpGame->townPool.size(); ++cityIndex) {
            const town& city = gpGame->townPool[cityIndex];
            if (city.playerOwner == who.playerOwner && city.garrisonHero == id) {
                found = true;
                break;
            }
        }
        if (found)
            continue;
        if (player.numHeroes < playerData::HERO_SLOT_COUNT) {
            player.heroes[player.numHeroes++] = id;
        } else {
            who.playerOwner = NO_PLAYER;
            who.restore_cell();
            p = -1; // Check the lists again as an unowned hero.
        }
    }
}

static int rosterTeam(int player)
{
    return unsigned(player) < kNumPlayers ? gpGame->GetTeam(player) : -1;
}

void repairHeroLists()
{
    if (!plugins())
        return;
    int i, j;
    for (i = 0; i < kNumHeroes; ++i) {
        const THeroID id = THeroID(i);
        hero& who = gpGame->heroPool[i];
        repairMobileHero(who, id);
        for (j = 0; j < gpGame->townPool.size(); ++j) {
            town& city = gpGame->townPool[j];
            if (city.garrisonHero != id && city.occupyingHero != id)
                continue;
            if (who.playerOwner != NO_PLAYER && city.playerOwner != who.playerOwner &&
                    rosterTeam(city.playerOwner) == rosterTeam(who.playerOwner))
                continue;
            if (who.playerOwner != NO_PLAYER && city.playerOwner == who.playerOwner &&
                    city.get_location() == who.get_location()) {
                if (city.garrisonHero == city.occupyingHero) {
                    city.occupyingHero = eHeroNone;
                    who.restore_cell();
                }
                continue;
            }
            if (city.garrisonHero == id)
                city.garrisonHero = eHeroNone;
            if (city.occupyingHero == id) {
                city.occupyingHero = eHeroNone;
                who.restore_cell();
            }
        }
    }
    for (i = 0; i < kNumPlayers; ++i) {
        playerData& player = gpGame->player[i];
        if (!gpGame->playerDead[i] && player.numHeroes >= 0)
            for (j = player.numHeroes; j < playerData::HERO_SLOT_COUNT; ++j)
                player.heroes[j] = eHeroNone;
    }
    for (i = 0; i < gpGame->townPool.size(); ++i) {
        town& city = gpGame->townPool[i];
        if (city.mapX >= MAP_WIDTH || city.mapY >= MAP_HEIGHT || city.mapZ >= gpGame->GetNumMapLevels())
            continue;
        NewmapCell& tile = *gpGame->get_cell(city.get_location());
        if (tile.type != HERO || unsigned(tile.GetHeroId()) >= kNumHeroes ||
                gpGame->heroPool[tile.GetHeroId()].get_location() == city.get_location())
            continue;
        tile.type = TOWN;
        tile.extraInfo = i;
        tile.is_trigger = true;
        city.occupyingHero = eHeroNone;
    }
}
} // namespace Era
