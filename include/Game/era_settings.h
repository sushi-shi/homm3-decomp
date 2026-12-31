#ifndef HOMM3_ERA_SETTINGS_H
#define HOMM3_ERA_SETTINGS_H

#include "Platform/Settings.h"

namespace Era {

// What the plugins of the WoG mod let a player set: "ERA_SystemOptionsExtension.era"
// ([Settings.Extra] and its part CombatStackHealthBar in heroes3.ini) and
// "Interface_EnhancedCreatureInformation.era" (an .ini of its own). The port keeps the values
// under the same names beside the game's own settings.
struct Settings {
    // Loading starts at the shipped defaults, even if a preferences key is absent.
    // Null if there are none yet.
    void load(platform::Settings key);
    void save(platform::Settings key) const;

    int quickAutoResolve;           // the button for automatic combat, as Q, ends the battle at once
    int battleQueue;
    int quickCombatType;            // QuickCombatType
    int healthBar;
    int smoothMapScroll;
    int saveBeforeBattle;
    int alternativeClick;
    int backgroundLooping;

    int barHeld;                    // only while the key is down
    int barKey;                     // platform::Key
    int barProgressive;             // colours by what the creature has left
    float barFill;                  // hues, 0..1
    float barLoss;
    float barSaturation;
    float barShift;                 // pixels above the number of the stack, less than 0: below it

    int battleDialog;               // the larger window: in a battle, for an army, when hiring
    int armyDialog;
    int recruitmentDialog;
    int creatureSkills;
    int inactiveCreatureSkills;
    int commanderSkills;
    int battlePanel;                // the larger panel beside the battlefield

    // [Description] in Interface_EnhancedCreatureInformation.ini.
    int descriptionX;
    int descriptionY;
    int descriptionWidth;
    int descriptionHeight;
    int descriptionAlignment;

    // Settings that cannot be opened are written when System Options closes again.
    bool retrySave;
};

enum QuickCombatType { ManualCombat, QuickCombatWithSpells, QuickCombatWithoutSpells, AskForCombat };

// The values are read on first use and can be changed immediately.
Settings& settings();
bool saveSettings();
void resetHealthBar();
// Whether the platform::Key can show the health bars: the letters, digits, signs, Ctrl, Shift and Alt.
bool barKeyAllowed(int key);

}

#endif
