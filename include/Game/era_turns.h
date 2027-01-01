#ifndef HOMM3_ERA_TURNS_H
#define HOMM3_ERA_TURNS_H

class army;
class combatManager;

namespace Era {
bool queueInstalled();
enum { QueueSize = 12 };
struct BattleTurn {
    army* stack;
    // Rounds from now. The round during placement belongs to the asterisk.
    int round;
};

// Predict the bar without running NextArmy, which would check morale and change the
// battle. The first- and second-phase previews use the same waiting and speed rules.
int upcomingTurns(combatManager& battle, bool secondPhase, BattleTurn (&turns)[QueueSize]);
void turnCount(int troops, char (&text)[16]);
}
#endif
