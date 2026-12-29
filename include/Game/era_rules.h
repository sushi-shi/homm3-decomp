#ifndef HOMM3_ERA_RULES_H
#define HOMM3_ERA_RULES_H

#include "era_rule_settings.h"

namespace Era {
// The switches and limits of `game.rules`, see era/world.py. Outside of a
// scenario with rules each one has the value of the plain game.
int setting(World::Setting which);
void changeSetting(World::Setting which, int value);
void plainRules();
// All of them, reset, for the definitions of the features to fill in.
int* settingValues();
}

#endif
