#ifndef HOMM3_ERA_STRIKES_H
#define HOMM3_ERA_STRIKES_H

#include "era_choices.h"

class army;

namespace Era {
struct BattleActor;
struct BattleArrival;
struct BattleFormation;
void snapshotFormation(BattleFormation& out, const army& actor);
bool wantsArrival(const BattleArrival& request);
bool validArrival(const army& actor, const BattleArrival& request);
army* callReinforcement(const army& actor, const BattleArrival& request);

struct BattleCue;
struct BattleImpact;

void snapshotActor(BattleActor& out, const army* stack);
bool matchesActor(const BattleActor& previous, const army* stack);
void snapshotImpact(BattleImpact& out, const army* source, const army* target,
                    int hex = -1, bool ranged = false, bool indirect = false);
bool validSample(const char* wave, unsigned size);
bool validCue(const BattleCue& cue);
void showCue(army& at, const BattleCue& cue);
int stackHealth(int count, int hp, int lost);
bool activeStrike(const army& source, const army& target);
void resetRoundMarks(const army& stack);

enum StrikeRole {
    StrikeOrdinary = BattleImpactRoleOrdinary, StrikePreemptive = BattleImpactRolePreemptive,
    StrikeCounter = BattleImpactRoleCounter, StrikeExtraCounter = BattleImpactRoleExtraCounter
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
    int hex;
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
