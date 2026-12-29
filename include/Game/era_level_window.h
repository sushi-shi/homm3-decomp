#ifndef HOMM3_ERA_LEVEL_WINDOW_H
#define HOMM3_ERA_LEVEL_WINDOW_H

class hero;

namespace Era {
// ERA Scripts 733: the level window with room for three skills. "offers" are frames
// of secskill.def as in skillOffer, -1 for an empty place. Returns the place
// that the player takes, or -1 without a skill to take. "wins" is the primary skill.
int askThreeSkills(hero* who, int wins, const int* offers);
}
#endif
