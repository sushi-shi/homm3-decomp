#ifndef HOMM3_ERA_GENERATION_H
#define HOMM3_ERA_GENERATION_H

#include "era_plugin_random.h"
#include "heroid.h"
#include <bitset>
#include <string>
#include <vector>

struct TRmgKind;

class widget;
class heroWindow;
class NewfullMap;

namespace Era {
// Load the shared creature sheet and the game's optional expansion roster.
bool loadCreatureTable();
// Enables the expansion generator and its two pregame controls together.
bool generationEnabled();
// Give the generator of random maps WoG's table of objects and the treasures of the mods.
// The choices of the player in the window "Generation Settings" come on top of them.
bool extendGenerator();
void releaseGeneration();
// Hold the resolved selection until the generated map starts. Saving a
// random map to disk without launching it creates no pending choice.
class GenerationLaunch {
public:
    explicit GenerationLaunch(bool generated);
    ~GenerationLaunch();
private:
    GenerationLaunch(const GenerationLaunch&);
    GenerationLaunch& operator=(const GenerationLaunch&);
};
// Object settings, including a variant of -1 for each type as a whole.
std::vector<TRmgKind> configuredKinds();
// Object templates declared by the selected Luau modules before the
// map tables for high bank and dwelling IDs are built.
std::vector<int> declaredVariants(int type);
// The RMG plugin has a separate random stream for settings, object
// information pictures and the Spell Market.
extern PluginRandom g_generationRandom;
// The same pregame roster applies in the scenario window and on the generated map.
bool generationHeroes(bool original, std::bitset<kNumHeroes>& available);
// Terrain variants, placed creature banks and linked dwellings on loaded maps.
void readExtraTemplates(NewfullMap& map);
// Empty when all additional object pictures and masks are available.
std::string missingObjectResources();
// The window "Generation Settings" of the menu "New Game".
void generationSettings();
// The two panels of the starting town and hero picker.
widget* selectionPanel(int left, int width, int height);
// Return the arrow to press or the turn timer after a single wheel step.
int selectionWheel(heroWindow& window, int item, bool up, bool editable);
// The optional Fix Lite replacement for the Mirror in WoG's zobjcts.txt.
std::string mirrorTemplate();
}
#endif
