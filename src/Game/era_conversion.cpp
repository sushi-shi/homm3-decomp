#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "misc.h"
#include "mapcell.h"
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

} // namespace Era
