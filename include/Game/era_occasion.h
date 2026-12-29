#ifndef HOMM3_ERA_OCCASION_H
#define HOMM3_ERA_OCCASION_H

#include "bridge.h"

namespace Era {
// An occasion with steps of the game's own between the rules, such as the
// start of a turn. The rules run from the highest priority down. A rule may
// show a dialog or fight, so the occasion ends when another player or
// another map has taken over.
class Occasion {
    Listener m_next;
    int m_player, m_seat;
    bool m_first, m_pending;
    Occasion(const Occasion&);
    Occasion& operator=(const Occasion&);
public:
    // MapRead, MapPrepared, DayStarted, TurnStarted or TurnEnded.
    explicit Occasion(Event hook, int player = -1, bool first = false);
    // The priority of the next rule. False after the last one.
    bool next(int& priority) const;
    void run();
    // The rules with a higher priority.
    void before(int priority);
    void finish();
};
}

#endif
