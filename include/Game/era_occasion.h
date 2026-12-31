#ifndef HOMM3_ERA_OCCASION_H
#define HOMM3_ERA_OCCASION_H

#include "bridge.h"
#include "era_actor.h"
#include "playercount.h"

namespace Era {
// An occasion with steps of the game's own between the rules, such as the
// start of a turn. The rules run from the highest priority down. A step at
// priority n comes before the rules of the same priority.
//
// A rule may show a dialog or fight. So the occasion is over once another
// player or another map has taken over, or its player is out of the game.
// Then neither rules nor steps may follow.
class Occasion {
    Listener m_next;
    MemoryActor m_map;
    int m_player, m_seat;
    bool m_first, m_pending, m_running;
    bool current() const;
    Occasion(const Occasion&);
    Occasion& operator=(const Occasion&);
public:
    // MapRead, MapPrepared, DayStarted, TurnStarted or TurnEnded.
    explicit Occasion(Event hook, int player = NO_PLAYER, bool first = false);
    // The priority of the next rule. False after the last one.
    bool next(int& priority) const;
    void run();
    // The rules with a higher priority. False when the occasion is over.
    bool before(int priority);
    void finish();
};

// Whether this is the first turn of the day. The answer is yes only once.
bool opensDay();
}

#endif
