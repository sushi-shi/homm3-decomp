// The editor's saved settings. Each setting is a file-local value exported
// as a const reference and changed through its setter; load and save keep
// them with the game's own settings (Platform/Settings.h).
#ifndef HOMM3_EDITOR_OPTIONS_H
#define HOMM3_EDITOR_OPTIONS_H

#include "fixed_ints.h"

namespace SOptions {
// The longest autosave period in minutes; a longer saved one turns
// autosave off.
const u32 kMaxAutosaveMinutes = 60;
// A saved frequency above the placement operation's limit returns to this value.
const u32 kDefaultSpecialTileFrequency = 4;

extern const i32& kZoom;
extern const bool& kGrid;
extern const bool& kPassability;
extern const bool& kAnimation;
extern const bool& kCycling;
extern const u32& kAutosaveMinutes;
extern const u32& kSpecialTileFrequency;

void load();
void setZoom(i32 zoom);
void setGrid(bool bGrid);
void setPassability(bool bPassability);
void setAnimation(bool bAnimation);
void setCycling(bool bCycling);
void setAutosaveMinutes(u32 minutes);
void setSpecialTileFrequency(u32 frequency);
void save();
}

#endif
