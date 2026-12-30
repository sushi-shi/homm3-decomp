#ifndef HOMM3_ERA_STRIKES_H
#define HOMM3_ERA_STRIKES_H

#include "era_choices.h"

class army;

namespace Era {
bool validSample(const char* wave, unsigned size);
int stackHealth(int count, int hp, int lost);
bool activeStrike(const army& source, const army& target);

enum StrikeRole {
    StrikeOrdinary = BlowRoleAttack, StrikePreemptive = BlowRolePreempt,
    StrikeCounter = BlowRoleReply, StrikeExtraCounter = BlowRoleExtra
};

// One call of the inner melee or ranged attack. A child blow temporarily
// replaces the contact, independently of whose turn or action it is.
class StrikeFrame {
    const StrikeFrame* m_previous;
    StrikeFrame(const StrikeFrame&);
    StrikeFrame& operator=(const StrikeFrame&);
public:
    const army* source;
    const army* target;
    int sourceGeneration;
    int targetGeneration;
    bool ranged;
    StrikeRole role;
    int ordinal;
    int depth;

    StrikeFrame(const army* source, const army* target, bool ranged, StrikeRole role, int ordinal);
    ~StrikeFrame();
    static const StrikeFrame* current();
};
}
#endif
