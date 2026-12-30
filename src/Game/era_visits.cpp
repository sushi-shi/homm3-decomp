#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "secondaryskill.h"
#include "era.h"
#include "era_landmarks.h"
#include "bridge.h"
#include "era_visits.h"

namespace Era {
namespace {

// Diplomacy reports only an outcome and a square. Keep the receiver
// on the visit stack so a nested battle cannot replace its caller.
AdventureVisit* s_visit;

}

AdventureVisit::AdventureVisit(const hero& h, const NewmapCell& cell, const type_point& point)
    : m_actor(MemoryActor::forHero(h.id,h.playerOwner)), m_outer(s_visit),
      m_band(BandEndNone), m_id(h.id), m_player(h.playerOwner),
      m_x(point.x), m_y(point.y), m_z(point.z), m_kind(cell.type), m_subtype(cell.objectIndex),
      m_instance(cell.is_trigger ? int(cell.object_type_index) : CatalogIdNone),
      m_number(cell.type == LITH_TWOWAY ? cell.extraInfo : CatalogIdNone), m_skill(eSecSkillNone),
      m_day(gpGame ? gpGame->get_current_turn() : 0),
      m_active(plugins() && unsigned(h.id) < kNumHeroes && unsigned(h.playerOwner) < kNumPlayers)
{
    s_visit = this;
    if (m_active && m_kind == WITCH_HUT)
        m_skill = cell.get_witch_skill();
}

AdventureVisit::~AdventureVisit()
{
    s_visit = m_outer;
}

// Accept a single result for this square, including a recruit dismissed
// immediately.
void bandGone(BandEndNames end, const type_point& point)
{
    AdventureVisit* v = s_visit;
    if (v && v->m_active && v->m_kind == MONSTER && v->m_band == BandEndNone && v->m_actor.sameMap() &&
        type_point(v->m_x, v->m_y, v->m_z) == point)
        v->m_band = end;
}

int bandEnd(const type_point& point)
{
    const AdventureVisit* v = s_visit;
    return v && type_point(v->m_x, v->m_y, v->m_z) == point ? v->m_band : BandEndNone;
}

bool AdventureVisit::same(const NewmapCell& cell) const
{
    return cell.type == m_kind && cell.objectIndex == m_subtype &&
        (cell.is_trigger ? int(cell.object_type_index) : CatalogIdNone) == m_instance &&
        (m_kind != LITH_TWOWAY || cell.extraInfo == m_number) &&
        (m_kind != WITCH_HUT || cell.get_witch_skill() == m_skill);
}

bool AdventureVisit::refresh(hero*& visitor, NewmapCell*& cell, bool requireObject) const
{
    if (!m_active)
        return true;
    if (!m_actor.current())
        return false;
    visitor = gpGame->GetHero(THeroID(m_id));
    cell = gpGame->get_cell(type_point(m_x,m_y,m_z));
    return visitor && visitor->playerOwner == m_player && cell && (!requireObject || same(*cell));
}

bool AdventureVisit::resume(hero*& h, NewmapCell*& cell, bool requireObject)
{
    if (!m_active || m_actor.current())
        return refresh(h,cell,requireObject);
    if (!m_actor.sameMap() || gpGame->get_current_turn() != m_day)
        return false;
    const MemoryActor survivor = MemoryActor::forHero(m_id,m_player);
    if (!survivor.current())
        return false;
    NewmapCell* target = gpGame->get_cell(type_point(m_x,m_y,m_z));
    if (!target || (requireObject && !same(*target)))
        return false;
    m_actor = survivor;
    return refresh(h,cell,requireObject);
}

bool AdventureVisit::preparePile(hero*& h, NewmapCell*& cell, bool refilled)
{
    if (!refresh(h,cell,!refilled) || cell->type != RESOURCE || !prepareResourcePile(cell) ||
        (m_active && (cell->is_trigger ? int(cell->object_type_index) : CatalogIdNone) != m_instance))
        return false;
    // A rule can put other goods into the pile. This is the one authorized
    // type change.
    m_subtype = cell->objectIndex;
    return true;
}

bool AdventureVisit::known() const
{
    return !m_active || m_kind != PYRAMID || !m_subtype;
}
}
