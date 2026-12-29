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
// The .def file that a rule chose for the heroes of a class, or nothing.
std::string generalSprite(int profession, bool female);
// The value for the next game, for the menus. Outside of a scenario only.
int menuSetting(World::Setting which);
// Undoes `breed`, `speed` and `trait` when the scenario is over.
namespace World {
void restoreTables();
}
// All of them, reset, for the definitions of the features to fill in.
int* settingValues();
}

#endif
