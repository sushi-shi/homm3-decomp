#ifndef HOMM3_PLATFORM_SETTINGS_H
#define HOMM3_PLATFORM_SETTINGS_H

#include "fixed_ints.h"
#include "PlatformTypes.h"

// The game's settings: named numbers and texts under a path such as
// "SOFTWARE\New World Computing\...\1.0". They are the keys and values that
// the original kept in the registry, in registry.reg in the player's folder.
namespace platform {

struct SettingsKey;
typedef SettingsKey* Settings;

// False if there are no settings under path.
bool PLATFORM_CALL openSettings(const char* path, Settings* settings);
bool PLATFORM_CALL openSettingsToRead(const char* path, Settings* settings);

// Opens the settings under path, making the key if there is none.
bool PLATFORM_CALL createSettings(const char* path, Settings* settings);
// Saves what was written.
void PLATFORM_CALL closeSettings(Settings settings);

// Reads a number (four bytes) or a text into data. size is the room there
// and becomes the setting's size. False, with data unchanged, if there is
// no such setting or it does not fit.
bool PLATFORM_CALL readSetting(Settings settings, const char* name, void* data, u32* size);
bool PLATFORM_CALL settingIsText(Settings settings, const char* name);

// Other Settings see what is written only after closeSettings.
// number points to the four bytes of the value.
void PLATFORM_CALL writeNumber(Settings settings, const char* name, const void* number);
void PLATFORM_CALL writeText(Settings settings, const char* name, const char* text, u32 size);

}

#endif
