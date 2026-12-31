#ifndef HOMM3_ERA_TRANSLATION_H
#define HOMM3_ERA_TRANSLATION_H

#include "fixed_ints.h"

namespace Era {
class ConfigurationExport;
// Load structural settings once after the game has read all its tables.
void loadTableOverrides();
// Update names when changing languages and after a scenario has restored
// the names it started with. A network game gets the unmodified tables.
void translateNames();
// The game has filled its tables in another language of its own. Take these texts as the
// original ones and put the names of the mods over them again.
void renewNames();
void exportTables(ConfigurationExport& output);
// The original installs these fixes before opening the main menu. Use
// their values in menu exports even while the scenario hooks are idle.
int pluginSkillRank(int hero, int slot, int current, bool restore = false);
u32 pluginSpellFlags(int spell, u32 current, bool restore = false);
// Only the name can change when a mod switches languages.
const char*& objectNameSlot(int type);
}
#endif
