#ifndef HOMM3_ERA_CLASSES_H
#define HOMM3_ERA_CLASSES_H

#include "secondaryskill.h"
#include "era_actor.h"

class hero;
namespace Era {
const char* className(const hero* who);

// In place of the skill that stands for the joined ones when none of them does.
enum { NoJoinedSkill = 0 };

// What a level brings, until it is given to the hero.
struct LevelPlan {
    enum { GameOffer = -2 };
    int primary;            // -1 for none
    int offers[2];          // skills, GameOffer leaves the draw to the game
    int learned;
    int heroId, owner, level;
    int joined;             // the one of the joined machine skills, 0 if they are not joined
    MemoryActor scope;
    bool active;
    const bool* forbidden;
    // An Expert who may rise further counts as Advanced for the draw.
    signed char levels[kNumSecSkills];
    int ranks[kNumSecSkills];
    char note[80], words[128];

    LevelPlan(const hero* who, int stat, const bool* bans = NULL);
    void read(const hero* who);
    // The same hero still has this level and serves the same player.
    bool current(const hero* who) const;
    bool unchanged(const hero* who) const;
    bool mayOffer(const hero* who, int skill) const;
    // What the level window tells of the primary skill.
    const char* lines(char* text) const;
};
// The rules hear of the level, may change the plan or give everything
// themselves, and hear of its end. Each is over once the hero has changed,
// see `current`.
void levelGained(hero& who, LevelPlan& plan);
bool levelOffered(hero& who, LevelPlan& plan);
void levelSettled(const hero& who, const LevelPlan& plan, int more);
// Whether a level may offer the hero this skill, also between two levels.
bool mayLearn(const hero& who, int skill);
int experienceRoom(const hero& h);

int chooseDetails(const char* question, const char* const* options, int count,
                  const char* const* details);
}
#endif
