#ifndef HOMM3_ERA_SYSTEM_OPTIONS_H
#define HOMM3_ERA_SYSTEM_OPTIONS_H

// The options window of ERA_SystemOptionsExtension.era. It stands in place of the system
// options of the map and of the combat options, and opens from the main menu too.
namespace Era {
enum OptionsPlace { FromMenu, FromMap, FromBattle };
// Both side panels need the 800 x 600 field plus the margins.
bool queueSelectable(OptionsPlace place, int width, int height);
// What the player leaves the window with: a command of TMainMenu or DIALOG_RETURN_OK. The
// settings are written.
int systemOptions(OptionsPlace place);
// The entry in the list of the main menu.
void menuOptions();
// Leaves the battle with a command of the window (Era::FastQuitToGameMenu).
void leaveBattle(int command);
}
#endif
