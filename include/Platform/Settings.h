#ifndef HOMM3_PLATFORM_SETTINGS_H
#define HOMM3_PLATFORM_SETTINGS_H

#include "fixed_ints.h"

// The game's settings: named numbers and texts under a path such as
// "SOFTWARE\New World Computing\...\1.0". On Windows they are values of
// a key below HKEY_LOCAL_MACHINE and each function is the original
// registry call, inline here. Elsewhere the same keys and values are kept
// in registry.reg in the player's folder (src/Platform/Settings.cpp).
#ifdef _WIN32
#include <windows.h>
#endif

namespace platform {

#ifdef _WIN32

typedef HKEY Settings;

// False if there are no settings under path.
inline bool openSettings(const char* path, Settings* settings)
{
    return RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_ALL_ACCESS, settings)
        == ERROR_SUCCESS;
}

inline bool openSettingsToRead(const char* path, Settings* settings)
{
    return RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, settings) == ERROR_SUCCESS;
}

// Opens the settings under path, making the key if there is none.
inline bool createSettings(const char* path, Settings* settings)
{
    return RegCreateKeyA(HKEY_LOCAL_MACHINE, path, settings) == ERROR_SUCCESS;
}

inline void closeSettings(Settings settings)
{
    RegCloseKey(settings);
}

// Reads a number (four bytes) or a text into data. size is the room there
// and becomes the setting's size. False, with data unchanged, if there is
// no such setting or it does not fit.
inline bool readSetting(Settings settings, const char* name, void* data, u32* size)
{
    DWORD bytes = *size;
    const bool found = RegQueryValueExA(settings, name, NULL, NULL,
        static_cast<BYTE*>(data), &bytes) == ERROR_SUCCESS;
    *size = bytes;
    return found;
}

inline bool settingIsText(Settings settings, const char* name)
{
    DWORD type;
    return RegQueryValueExA(settings, name, NULL, &type, NULL, NULL) == ERROR_SUCCESS
        && type == REG_SZ;
}

// number points to the four bytes of the value.
inline void writeNumber(Settings settings, const char* name, const void* number)
{
    RegSetValueExA(settings, name, 0, REG_DWORD, static_cast<const BYTE*>(number), 4);
}

inline void writeText(Settings settings, const char* name, const char* text, u32 size)
{
    RegSetValueExA(settings, name, 0, REG_SZ,
        static_cast<const BYTE*>(static_cast<const void*>(text)), size);
}

#else

struct SettingsKey;
typedef SettingsKey* Settings;

bool openSettings(const char* path, Settings* settings);
bool openSettingsToRead(const char* path, Settings* settings);
bool createSettings(const char* path, Settings* settings);
void closeSettings(Settings settings);
bool readSetting(Settings settings, const char* name, void* data, u32* size);
bool settingIsText(Settings settings, const char* name);
void writeNumber(Settings settings, const char* name, const void* number);
void writeText(Settings settings, const char* name, const char* text, u32 size);

#endif

}

#endif
