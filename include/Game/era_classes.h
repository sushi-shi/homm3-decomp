#ifndef HOMM3_ERA_CLASSES_H
#define HOMM3_ERA_CLASSES_H

#include "era_choices.h"
#include "secondaryskill.h"
#include "era_actor.h"

class hero;
namespace Era {
const char* className(const hero* who);
// A level is a short-lived proposal. Nested awards and inspections have
// their own virtual ranks, class, rolled primary and secondary offers.
typedef HeroLevelPhaseNames LevelPhase;
enum LevelAction {
    HeroLevelActionPass = HeroLevelResultActionPass,
    HeroLevelActionPrepare = HeroLevelResultActionPrepare,
    HeroLevelActionChoices = HeroLevelResultActionChoices,
    HeroLevelActionGrant = HeroLevelResultActionGrant,
    HeroLevelActionReview = HeroLevelResultActionReview,
    HeroLevelActionRecruit = HeroLevelResultActionRecruit,
    HeroLevelActionWarfare = HeroLevelResultActionWarfare,
    HeroLevelActionGifts = HeroLevelResultActionGifts,
    HeroLevelActionTrain = HeroLevelResultActionTrain,
    HeroLevelActionTravel = HeroLevelResultActionTravel,
    HeroLevelActionRetrain = HeroLevelResultActionRetrain
};

struct LevelPlan {
    int primary, options[3], selected, target, learned;
    int heroId, owner, level, warfare;
    MemoryActor scope;
    bool active;
    const bool* forbidden;
    signed char levels[kNumSecSkills];
    int ranks[kNumSecSkills];
    bool third, banked, interactive;
    char note[80];

    LevelPlan(const hero* who, int stat, int last, const bool* bans=0);
    void readRanks(const hero* who);
    bool current(const hero* who) const;
    bool unchanged(const hero* who) const;
};

void runLevel(hero* who, LevelPlan& plan, LevelPhase phase);
bool promotion(hero* who, LevelPlan& plan, bool interactive);
int experienceRoom(const hero& h);

int chooseDetails(const char* question, const char* const* options, int count,
                  const char* const* details);
}
#endif
