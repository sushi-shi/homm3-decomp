#ifndef HOMM3_ERA_TURN_ORDER_H
#define HOMM3_ERA_TURN_ORDER_H

#include "era_occasion.h"
#include "module_memory.h"

class NewmapCell;
class hero;
struct type_point;

namespace Era {

void resetTurnOrder();
void beginDay();
bool opensDay();
bool settleTurn(bool first);
void snapshotHero(TurnHero& dst, const hero& h, bool inspect = true);

// Keep a cursor only while the same world and active seat own this phase.
// A native operation at priority n precedes subscribers tied at n.
// The rules of a general hook take their turns between the subscribers of
// Turn. A hook that covers two phases keeps the first one above `base`.
class TurnOrder {
    const TurnPhaseNames m_phase;
    const int m_player, m_seat, m_defeated;
    const bool m_first;
    MemoryActor m_actor;
    Listener m_listener;
    Occasion* const m_rules;
    const int m_base;
    enum State { Inactive, Pending, Complete, Interrupted } m_state;
    TurnOrder(const TurnOrder&);
    TurnOrder& operator=(const TurnOrder&);
    bool current() const;
    void resumeBattle(int day);
    bool advance(int priority, bool drain);
    bool ruleDue(int priority, bool drain, int& waiting) const;
    void runRule();
    bool snapshot(Turn& e, const MemoryActor& actor, int heroId, const TurnCandidates* candidates,
                  bool inspect) const;
    void visit(int heroId, const TurnCandidates* candidates = NULL, int walk = WalkNone);
    void complete(const Turn& e, const TurnResult& r, const MemoryActor& actor, const TurnCandidates* candidates);
    void heroes(int walk, bool refresh);
    void objects(const Turn& e, const TurnResult& r);
    bool handlerFor(Event event, Listener& handler) const;
    void actors(const Turn& e, const TurnActors& plan);
    void tavern(const Turn& e, const TurnResult& r);
    void markets(const Turn& summary);
    void dwellings(const Turn& summary, int compare);
    bool visitObject(const Turn& e, NewmapCell& c, const type_point& p, int row, int total,
                     int& replacements, const TurnObjects& request);
public:
    TurnOrder(TurnPhaseNames phase, int player, bool first, int defeated = -1, Occasion* rules = NULL, int base = 0);
    bool before(int priority) { return advance(priority, false); }
    bool finish() { return advance(0, true); }
};

}
#endif
