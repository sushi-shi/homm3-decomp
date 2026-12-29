#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "mapcell.h"
#include "era_cells.h"
#include "artifact.h"
#include "spelldefs.h"
#include "era_creature_bank.h"

namespace Era {

bool canUncover(const NewmapCell* cell)
{
    return (cell->type != HERO || cell->extraInfo < kNumHeroes) &&
           (cell->type != BOAT || cell->extraInfo < gpGame->boatPool.size());
}

static bool onMap(const type_point& p)
{
    return gpGame && unsigned(p.x) < MAP_WIDTH && unsigned(p.y) < MAP_HEIGHT &&
        unsigned(p.z) < gpGame->GetNumMapLevels();
}

// A stale target can still hold the id of a moving hero or a boat
// that now covers another tile. Only undo a cover that we actually lift.
static bool covers(const type_obscuring_object* visitor, const NewmapCell* cell)
{
    if (!visitor || !visitor->is_on_map())
        return false;
    const type_point at = visitor->get_location();
    return onMap(at) && gpGame->get_cell(at) == cell;
}

Uncovered::Uncovered(const NewmapCell* cell) : m_hero(NULL), m_boat(NULL)
{
    if (!canUncover(cell))
        return;
    if (cell->type == HERO) {
        hero* h = gpGame->GetHero(cell->GetHeroId());
        if (covers(h, cell) && h->id == cell->GetHeroId()) {
            m_hero = h;
            h->restore_cell();
        }
    } else if (cell->type == BOAT) {
        boat* ship = gpGame->GetBoat(cell->extraInfo);
        if (covers(ship, cell) && ship->id == cell->extraInfo) {
            m_boat = ship;
            ship->restore_cell();
        }
    }
}

Uncovered::~Uncovered()
{
    if (m_hero)
        m_hero->obscure_cell();
    if (m_boat)
        m_boat->obscure_cell();
}

bool matchesObject(const NewmapCell& c, int kind, int subtype, bool exposedOnly)
{
    if (subtype >= 0 && c.objectIndex != subtype)
        return false;
    if (exposedOnly)
        return c.type == kind && c.is_trigger;
    // Placed events have no trigger flag.
    return canUncover(&c) && c.get_map_object() == kind && (kind == EVENT || c.cell_is_trigger());
}

NewmapCell* nextObject(int kind,int subtype,type_point& at)
{
    int x=at.x, y=at.y, z=at.z;
    for (;;) {
        if (++x>=MAP_WIDTH) {
            x=0;
            if (++y>=MAP_HEIGHT) {
                y=0;
                if (++z>=gpGame->GetNumMapLevels())
                    return NULL;
            }
        }
        NewmapCell* c=gpGame->worldMap.cell(x,y,z);
        if (matchesObject(*c,kind,subtype,false)) {
            at=type_point(x,y,z);
            return c;
        }
    }
}

static int poolIndex(const MapTarget& object, const ExtraInfoUnion& info)
{
    switch (object.kind) {
    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4:
        // The pool keeps the entry of a dwelling that another one replaced
        // on the same square. The object itself knows the right one.
        if (info.extraInfo < gpGame->generatorPool.size()) {
            const generator& home = gpGame->generatorPool[info.extraInfo];
            if (home.mapX == object.x && home.mapY == object.y && home.mapZ == object.z)
                return int(info.extraInfo);
        }
        return gpGame->GetGeneratorId(object.x,object.y,object.z);
    case MINE:
        return info.extraInfo < gpGame->minePool.size() ? int(info.extraInfo) : -1;
    case TOWN:
        return info.extraInfo < gpGame->townPool.size() ? int(info.extraInfo) : -1;
    case GARRISON:
        return gpGame->GetGarrisonId(object.x,object.y,object.z);
    }
    if (bankOf(object.kind,object.subtype) >= 0 && info.creature_bank_info.index < gpGame->creature_banks.size())
        return int(info.creature_bank_info.index);
    return -1;
}

bool targetAt(const type_point& point, MapTarget& out)
{
    if (!onMap(point))
        return false;
    type_point p = point;
    const NewmapCell* cell = gpGame->get_cell(p);
    if (!cell || !canUncover(cell))
        return false;
    const int instance = cell->object_type_index;
    const int kind = cell->get_map_object();
    if (kind == NOTHING)
        return false;
    if (!cell->cell_is_trigger() && kind != EVENT) {
        const NewfullMap& map = gpGame->worldMap;
        if (unsigned(instance) >= map.Objects.size() || map.Objects[instance].TypeID >= map.ObjectTypes.size())
            return false;
        p = map.Objects[instance].get_trigger();
        if (!onMap(p))
            return false;
        cell = gpGame->get_cell(p);
        if (!cell || !canUncover(cell) || !cell->cell_is_trigger() ||
            cell->get_map_object() != kind || cell->object_type_index != instance)
            return false;
    }
    out.x = p.x;
    out.y = p.y;
    out.z = p.z;
    out.kind = kind;
    out.subtype = cell->objectIndex;
    out.instance = instance;
    out.visible = cell->type;
    out.occupant = out.visible == HERO || out.visible == BOAT ? int(cell->extraInfo) : -1;
    // Cover replaces type, trigger and extraInfo only. Read the stored
    // bits without lifting the visitor or altering the map for a query.
    ExtraInfoUnion info;
    info.extraInfo = cell->get_map_extraInfo();
    out.pool = poolIndex(out,info);
    out.spell = -1;
    if (kind == SPELL_SCROLL) {
        int spell = info.IsCustomized() ? int(info.custom_spell_scroll_info.spell) : int(info.extraInfo);
        if (unsigned(spell) < kNumSpells)
            out.spell = spell;
    }
    return true;
}

int findTarget(int kind, int value, const type_point* omit, bool covered, int pick, MapTarget& out)
{
    out.kind = -1;
    int hits = 0;
    type_point at(-1,0,0);
    while (nextObject(kind,-1,at)) {
        if (omit && at == *omit)
            continue;
        MapTarget candidate;
        if (!targetAt(at,candidate) || (!covered && candidate.occupant >= 0))
            continue;
        if (kind == ARTIFACT && (unsigned(candidate.subtype) >= kNumArtifactTypes ||
            !akArtifactTraits[candidate.subtype].m_name))
            continue;
        if (kind == SPELL_SCROLL && candidate.spell < 0)
            continue;
        if (value >= 0 && value != (kind == SPELL_SCROLL ? candidate.spell : candidate.subtype))
            continue;
        if (hits == pick)
            out = candidate;
        ++hits;
    }
    return hits;
}

bool closedMine(int index)
{
    const mine& source = gpGame->minePool[index];
    const type_point at(source.mapX, source.mapY, source.mapZ);
    // An entry without a place yet belongs to a map that is still being read.
    if (unsigned(source.type) >= NUM_RESOURCES || !onMap(at))
        return false;
    const NewmapCell* gate = gpGame->get_cell(at);
    return gate->type == TAdventureObjectType(1) && !gate->is_trigger;
}

// Option 755 and the deeds of WoG 31 both enumerate type 53 with UN:U.
// A mine's place in the ownership list need not match its entrance's
// place on the map. A hero on the entrance still leaves the mine there.
int nextMine(type_point& at)
{
    NewmapCell* cell;
    while ((cell = nextObject(MINE, -1, at)) != NULL) {
        const u32 id = cell->get_map_extraInfo();
        if (id < gpGame->minePool.size() && unsigned(gpGame->minePool[id].type) < NUM_RESOURCES)
            return int(id);
    }
    return -1;
}

} // namespace Era
