#ifndef HOMM3_ERA_RULES_H
#define HOMM3_ERA_RULES_H

#include "era_rule_settings.h"

#include <string>

namespace Era {
// The switches and limits of `game.rules`, see era/world.py. Outside of a
// scenario with rules each one has the value of the plain game.
int setting(World::Setting which);
void changeSetting(World::Setting which, int value);
void plainRules();
// Apply a rule's faction list to an unassigned town or dwelling.
int randomTownChoices(int allowed);
// The .def file that a rule chose for the heroes of a class, or nothing.
std::string generalSprite(int profession, bool female);
// The value for the next game, for the menus. Outside of a scenario only.
int menuSetting(World::Setting which);
// The texts of the tables, until the scenario is over. `rank` is that of a skill
// and 0 for its name, or the row of a special building of the town `id`. A text
// is refused if it is too long for the screens of the game.
enum TableText { TextAbility, TextUnit, TextUnits, TextArtifact, TextArtifactName, TextSkill, TextBuilding,
                 TextHeroName, TextProfession, TextFaction, TextDwelling, TextDwellingInfo,
                 TextGenerator, TextSharedGenerator };
const char* tableText(int kind, int id, int rank = 0);
bool rewrite(int kind, int id, int rank, const char* text);
// For all heroes with a specialty of this kind, and with any subject for -1.
bool describeSpecialty(int kind, int subject, const char* text);
// Creatures of this kind return after a blow, as Harpies do.
void flyBack(int id, bool on);
// Undoes `breed`, `speed` and `trait` when the scenario is over.
namespace World {
void restoreTables();
}
// All of them, reset, for the definitions of the features to fill in.
int* settingValues();
}

#endif
