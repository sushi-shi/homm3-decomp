#ifndef HOMM3_ERA_CURSES_H
#define HOMM3_ERA_CURSES_H
class hero;
class widget;

// What the gods laid on a hero: HE:Y of ERM and the engine of WoG around it.
namespace Era {
// Two cups stand on the hero screen of ERA where the game writes the word
// Specialty and its name. The first tells of the god in the army, the second
// of blessings and curses.
enum Cup { GodCup, CurseCup };
bool cupsShown();
widget* newCup(Cup cup, int id);
int cupFrame(const hero* who, Cup cup);
// False: the click asks for the specialty.
bool openCup(const hero* who, Cup cup, bool popup);
}
#endif
