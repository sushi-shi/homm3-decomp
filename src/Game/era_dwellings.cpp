#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "town.h"
#include "creaturetype.h"
#include "recruit.h"
#include "era.h"
#include "era_creatures.h"
#include "era_dwellings.h"
#include "era_world_api.h"
#include "bridge.h"

#include <limits.h>

namespace Era {

bool recruitFree(generator& home, int slot, armyGroup& group)
{
    if (unsigned(slot) >= GENERATOR_CREATURE_SLOTS || home.type[slot] == eCreatureNone ||
        home.population[slot] <= 0)
        return false;
    // Add merges into the first matching slot, even in a full army.
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        if (group.armies[i] == home.type[slot]) {
            if (group.numTroops[i] > INT_MAX-home.population[slot])
                return false;
            break;
        }
    if (!group.Add(home.type[slot], home.population[slot]))
        return false;
    // GEM suppresses the pickup message. Only the delivered species leaves.
    home.population[slot] = 0;
    return true;
}

ExtraRecruits::ExtraRecruits(const town& city, recruitUnit& window)
    : m_town(city.id), m_unit(eCreatureNone), m_offered(0), m_stock(0)
{
    if (!handles(onEnlisting) || unsigned(city.playerOwner) >= kNumPlayers || window.MonType2 == eCreatureNone)
        return;
    Enlisting e = { city.id, window.MonType1 };
    EnlistingResult r = { eCreatureNone, 0 };
    if (!emit(e, r) || !unitAvailable(r.extra) || !r.stock)
        return;
    m_unit = r.extra;
    m_offered = m_stock = short(r.stock);
    window.MonType3 = TCreatureType(r.extra);
    window.available[2] = &m_stock;
    window.MonType4 = eCreatureNone;
    window.available[3] = NULL;
}

ExtraRecruits::~ExtraRecruits()
{
    if (m_stock >= m_offered)
        return;
    Enlisted e = { m_town, m_unit, m_offered - m_stock };
    EnlistedResult r;
    emit(e, r);
    World::settle();
}
}
