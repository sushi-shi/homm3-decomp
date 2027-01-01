#ifndef HOMM3_ERA_SPECIALTY_H
#define HOMM3_ERA_SPECIALTY_H

class hero;
namespace Era {
// Specialties that rules give to heroes. They last as long as the career of
// the hero, also on the next map of a campaign.
//
// A pair of creatures, `subject` and `other`, trains into a third one. Other
// specialties leave these two at -1. False if this game has no such thing.
bool specialize(int hero, int kind, int subject, int other, int into);
bool respecialized(int hero);
// The table of the specialties shows one that a rule gave for good.
bool specialtyInForce(int hero);
void loadSpecialty(int hero);
void loadSpecialties();
void restoreSpecialties();
// The frame of the specialty in un32.def and un44.def.
int specialtyPicture(int hero);
// Somebody new takes the place of a hero who serves nobody.
bool renewHero(hero& who);
}
#endif
