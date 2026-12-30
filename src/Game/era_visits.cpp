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
#include "era_rule_host.h"
#include "era_rule_orders.h"
#include "era_rule_sites.h"
#include "era_visits.h"

namespace Era {
namespace {

// Diplomacy reports only an outcome and a square. Keep the receiver
// on the visit stack so a nested battle cannot replace its caller.
AdventureVisit* s_visit;

bool shrineKind(int kind)
{
    return kind == SHRINE1 || kind == SHRINE2 || kind == SHRINE3;
}

}

AdventureVisit::AdventureVisit(const hero& h, const NewmapCell& cell, const type_point& point, bool human)
    : m_actor(MemoryActor::forHero(h.id,h.playerOwner)), m_outer(s_visit),
      m_resolution(MonsterPending), m_unit(-1), m_count(0), m_id(h.id), m_player(h.playerOwner),
      m_x(point.x), m_y(point.y), m_z(point.z), m_kind(cell.type), m_subtype(cell.objectIndex),
      m_instance(cell.is_trigger ? int(cell.object_type_index) : -1),
      m_number(cell.type == LITH_TWOWAY ? cell.extraInfo : -1), m_skill(-1),
      m_day(gpGame ? gpGame->get_current_turn() : 0),
      m_standardMonster(cell.type == MONSTER && !cell.IsCustomized()),
      m_active(plugins() && unsigned(h.id) < kNumHeroes && unsigned(h.playerOwner) < kNumPlayers),
      m_human(human), m_finished(false)
{
    s_visit = this;
    if (!m_active)
        return;
    if (m_kind == MONSTER) {
        m_unit = cell.objectIndex;
        m_count = cell.monster_info.qty;
    } else if (m_kind == WITCH_HUT)
        m_skill = cell.get_witch_skill();
}

AdventureVisit::~AdventureVisit()
{
    s_visit = m_outer;
}

// Accept a single result for this square, including a recruit dismissed
// immediately.
void resolveMonsters(MonsterOutcome outcome, const type_point& point)
{
    AdventureVisit* v = s_visit;
    if (!v || !v->m_active || v->m_finished || v->m_kind != MONSTER || v->m_resolution != MonsterPending ||
        !v->m_actor.sameMap() || v->m_x != point.x || v->m_y != point.y || v->m_z != point.z)
        return;
    v->m_resolution = outcome;
}

bool AdventureVisit::same(const NewmapCell& cell) const
{
    return cell.type == m_kind && cell.objectIndex == m_subtype &&
        (cell.is_trigger ? int(cell.object_type_index) : -1) == m_instance &&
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
        (m_active && (cell->is_trigger ? int(cell->object_type_index) : -1) != m_instance))
        return false;
    // A rule can put other goods into the pile. This is the one authorized
    // type change.
    m_subtype = cell->objectIndex;
    return true;
}

bool AdventureVisit::use()
{
    if (!m_active)
        return true;
    if (m_finished)
        return false;
    // A pickup, the well and a shrine have their own moments.
    if (m_kind != ARTIFACT && m_kind != SANCTUARY && m_kind != MAGIC_WELL && !shrineKind(m_kind) &&
        Rules::available(Rules::Visit)) {
        hero* visitor;
        NewmapCell* cell;
        if (!refresh(visitor, cell) || Rules::visit(*visitor, *cell, type_point(m_x, m_y, m_z), m_human))
            return false;
    }
    // A building whose feature is off never becomes an ordinary Pyramid.
    return m_kind != PYRAMID || !m_subtype;
}

// The Magic Well has refilled the hero's mana already. What it teaches is a
// second decision and cannot take that back.
void AdventureVisit::well()
{
    hero* visitor;
    NewmapCell* cell;
    if (m_active && !m_finished && refresh(visitor,cell))
        Rules::visit(*visitor, *cell, type_point(m_x,m_y,m_z), m_human);
}

void AdventureVisit::finish()
{
    hero* h;
    NewmapCell* cell;
    if (!m_active || m_finished || !resume(h,cell,false))
        return;
    m_finished = true;
    if (gpGame->get_current_turn() != m_day)
        return;
    const type_point p(m_x,m_y,m_z);
    // A supplemental service never consumes the normal spell lesson.
    if (shrineKind(m_kind) && Rules::available(Rules::Visit) && same(*cell))
        Rules::visit(*h, *cell, p, m_human);
    if (m_standardMonster && Rules::available(Rules::EncounterEnd) && m_count > 0 &&
        (m_resolution == MonsterDefeated || m_resolution == MonsterFled))
        Rules::cleared(*h, p, m_human, m_unit, m_count, m_resolution == MonsterFled);
}

// The Learning Stone's award before Learning.
int adventureExperience(const hero& h, const NewmapCell& cell)
{
    return cell.type != TRAINING_GROUNDS || (h.TrainingGroundFlags & (1UL << cell.GetItemId())) ? 0 :
        Rules::heroValue(h, Rules::Experience, 1000, 0, 10000000, cell.type, cell.objectIndex);
}

int discount(const hero* who)
{
    return who && Rules::available(Rules::Price) ? 100 - Rules::heroValue(*who, Rules::Price, 100, 10, 100) : 0;
}
}
