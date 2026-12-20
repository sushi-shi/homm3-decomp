#include "era_profile.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>

namespace Era {

static char g_profile[MAX_PATH];
static char g_games[MAX_PATH];
static char g_generated[MAX_PATH];
static char g_config[MAX_PATH];
static HANDLE g_configFile = INVALID_HANDLE_VALUE;

const char* profileDirectory()
{
    return g_profile[0] ? g_profile : NULL;
}

const char* profileConfig()
{
    return g_configFile != INVALID_HANDLE_VALUE ? g_config : NULL;
}

static bool ensureDirectory(const char* path)
{
    if (CreateDirectoryA(path, NULL))
        return true;
    DWORD attributes = GetFileAttributesA(path);
    return attributes != (DWORD)-1 && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}

// The save field admits 61 bytes before the suffix. Reserve enough space
// for "\Games\", the full field, ".CGM" and the terminator. Reject lossy
// conversion to the code page used by the game and its file readers.
static bool profilePath(char (&path)[MAX_PATH])
{
    WCHAR value[MAX_PATH], decoded[MAX_PATH];
    SetLastError(ERROR_SUCCESS);
    DWORD length = GetEnvironmentVariableW(L"H3ERA_PROFILE", value, MAX_PATH);
    path[0] = 0;
    if (!length)
        return GetLastError() == ERROR_ENVVAR_NOT_FOUND;
    if (length >= MAX_PATH || length < 3 || value[1] != ':' || value[2] != '\\'
        || !((value[0] >= 'A' && value[0] <= 'Z') || (value[0] >= 'a' && value[0] <= 'z')))
        return false;
    while (length > 3 && value[length - 1] == '\\')
        value[--length] = 0;

    const int maxRoot = MAX_PATH - sizeof("\\Games\\") - 61 - 4;
    if (!WideCharToMultiByte(CP_ACP, 0, value, -1, path, maxRoot + 1, NULL, NULL)
        || !MultiByteToWideChar(CP_ACP, 0, path, -1, decoded, MAX_PATH)
        || wcscmp(value, decoded) != 0)
        return false;
    DWORD attributes = GetFileAttributesA(path);
    return attributes != (DWORD)-1 && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}

bool setupProfile()
{
    char root[MAX_PATH];
    if (!profilePath(root))
        return false;

    if (g_configFile != INVALID_HANDLE_VALUE)
        CloseHandle(g_configFile);
    g_configFile = INVALID_HANDLE_VALUE;
    strcpy(g_profile, root);
    if (!root[0])
        return true;

    sprintf(g_games, "%s\\Games", root);
    sprintf(g_generated, "%s\\random_maps", root);
    if (!ensureDirectory(g_games) || !ensureDirectory(g_generated))
        return false;

    // A profile without a config stays vanilla for the whole process.
    // Keep a shared read handle so the launcher cannot replace a live
    // profile between campaign maps or when a game is reloaded.
    sprintf(g_config, "%s\\era.cfg", root);
    g_configFile = CreateFileA(g_config, GENERIC_READ, FILE_SHARE_READ, NULL,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    return g_configFile != INVALID_HANDLE_VALUE || GetLastError() == ERROR_FILE_NOT_FOUND;
}

const char* fileDirectory(const char* directory)
{
    if (g_profile[0]) {
        if (!stricmp(directory, "games"))
            return g_games;
        if (!stricmp(directory, "random_maps"))
            return g_generated;
    }
    return directory;
}

bool savePath(char (&path)[MAX_PATH], const char* filename)
{
    const char* directory = fileDirectory("Games");
    if (!filename || !*filename || strpbrk(filename, "\\/:*?\"<>|")
        || !strcmp(filename, ".") || !strcmp(filename, "..")
        || strlen(directory) + 1 + strlen(filename) >= MAX_PATH)
        return false;
    sprintf(path, "%s\\%s", directory, filename);
    return true;
}

}
