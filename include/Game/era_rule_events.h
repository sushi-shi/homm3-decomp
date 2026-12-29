#ifndef HOMM3_ERA_RULE_EVENTS_H
#define HOMM3_ERA_RULE_EVENTS_H

class hero;
namespace Era {
namespace Rules {
int mastery(const hero& who, int rank);
int recovery(const hero& who, int base);
bool trainingOffered(const hero* who);
bool training(hero& who, int skill = -1);
void gainedExperience(hero& who, int before);
void gainedLevels(hero& who, int before);
}
}
#endif
