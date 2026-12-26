#include "Platform/Settings.h"

namespace platform {

namespace {

HKEY native(Settings settings)
{
    return reinterpret_cast<HKEY>(settings);
}

bool open(const char* path, REGSAM access, Settings* settings)
{
    HKEY key;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, access, &key) != ERROR_SUCCESS)
        return false;
    *settings = reinterpret_cast<Settings>(key);
    return true;
}

}

bool PLATFORM_CALL openSettings(const char* path, Settings* settings)
{
    return open(path, KEY_ALL_ACCESS, settings);
}

bool PLATFORM_CALL openSettingsToRead(const char* path, Settings* settings)
{
    return open(path, KEY_READ, settings);
}

bool PLATFORM_CALL createSettings(const char* path, Settings* settings)
{
    HKEY key;
    if (RegCreateKeyA(HKEY_LOCAL_MACHINE, path, &key) != ERROR_SUCCESS)
        return false;
    *settings = reinterpret_cast<Settings>(key);
    return true;
}

void PLATFORM_CALL closeSettings(Settings settings)
{
    RegCloseKey(native(settings));
}

bool PLATFORM_CALL readSetting(Settings settings, const char* name, void* data, u32* size)
{
    DWORD bytes = *size;
    const bool found = RegQueryValueExA(native(settings), name, NULL, NULL,
        static_cast<BYTE*>(data), &bytes) == ERROR_SUCCESS;
    *size = bytes;
    return found;
}

bool PLATFORM_CALL settingIsText(Settings settings, const char* name)
{
    DWORD type;
    return RegQueryValueExA(native(settings), name, NULL, &type, NULL, NULL) == ERROR_SUCCESS
        && type == REG_SZ;
}

void PLATFORM_CALL writeNumber(Settings settings, const char* name, const void* number)
{
    RegSetValueExA(native(settings), name, 0, REG_DWORD, static_cast<const BYTE*>(number), 4);
}

void PLATFORM_CALL writeText(Settings settings, const char* name, const char* text, u32 size)
{
    RegSetValueExA(native(settings), name, 0, REG_SZ,
        reinterpret_cast<const BYTE*>(text), size);
}

}
