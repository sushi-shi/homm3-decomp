#include "era_profile.h"
#include "expansion.h"
#include "gzfile.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>

namespace Era {

static char g_profile[MAX_PATH];
static char g_games[MAX_PATH];
static char g_generated[MAX_PATH];
static char g_config[MAX_PATH];
static HANDLE g_configFile = INVALID_HANDLE_VALUE;
static HANDLE g_profileLock = INVALID_HANDLE_VALUE;
static bool g_adjacentConfig;

bool moddedProfile()
{
    return g_adjacentConfig || profileConfig() != NULL;
}

const char* profileDirectory()
{
    return g_profile[0] ? g_profile : NULL;
}

const char* profileConfig()
{
    return g_configFile != INVALID_HANDLE_VALUE ? g_config : NULL;
}

// h3era permits several instances. A selected modded profile already
// holds its own playing.lock. Keep Complete's named event for vanilla
// and direct starts that still share a save directory.
HANDLE createGameEvent()
{
    if (profileConfig())
        return CreateEventA(NULL, 0, 0, NULL);
    HANDLE instance = CreateEventA(NULL, 0, 0, "Heroes III");
    if (instance && GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(instance);
        return NULL;
    }
    return instance;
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
static bool directoryVariable(const WCHAR* variable, char (&path)[MAX_PATH])
{
    WCHAR value[MAX_PATH], decoded[MAX_PATH];
    SetLastError(ERROR_SUCCESS);
    DWORD length = GetEnvironmentVariableW(variable, value, MAX_PATH);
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

void closeProfile()
{
    closeMenu();
    if (g_configFile != INVALID_HANDLE_VALUE)
        CloseHandle(g_configFile);
    if (g_profileLock != INVALID_HANDLE_VALUE)
        CloseHandle(g_profileLock);
    g_configFile = g_profileLock = INVALID_HANDLE_VALUE;
    g_profile[0] = 0;
    g_adjacentConfig = false;
    ResourceManager::SetExpansionDirectory(NULL);
}

static bool setupResourceDirectory()
{
    char path[MAX_PATH];
    if (!directoryVariable(L"H3ERA_RESOURCES", path))
        return false;
    ResourceManager::SetExpansionDirectory(path);
    return true;
}

static void holdConfig()
{
    g_configFile = CreateFileA(g_config, GENERIC_READ, FILE_SHARE_READ, NULL,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
}

bool readFile(const char* path, std::string& data)
{
    data = "";
    FILE* file = fopen(path, "rb");
    if (!file)
        return false;
    char part[4096];
    size_t size;
    while ((size = fread(part, 1, sizeof(part), file)) != 0)
        data.append(part, size);
    const bool whole = !ferror(file);
    fclose(file);
    return whole;
}

bool replaceFile(const char* path, const std::string& data)
{
    char temp[MAX_PATH];
    if (strlen(path) + 5 > sizeof(temp))
        return false;
    sprintf(temp, "%s.new", path);
    FILE* file = fopen(temp, "wb");
    if (!file)
        return false;
    bool whole = fwrite(data.data(), 1, data.size(), file) == data.size();
    whole = fclose(file) == 0 && whole;
    const bool held = whole && g_configFile != INVALID_HANDLE_VALUE && !stricmp(path, g_config);
    if (held)
        CloseHandle(g_configFile);
    if (whole)
        whole = MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!whole)
        DeleteFileA(temp);
    if (held) {
        holdConfig();
        whole = whole && g_configFile != INVALID_HANDLE_VALUE;
    }
    return whole;
}

bool setupProfile()
{
    char root[MAX_PATH];
    if (!directoryVariable(L"H3ERA_PROFILE", root))
        return false;

    closeProfile();
    if (!root[0]) {
        if (!setupResourceDirectory())
            return false;
        // A direct start can run ERA without a launcher lock. Remember
        // this once, before the window seeds the scenario picker.
        char folder[MAX_PATH], config[MAX_PATH];
        g_adjacentConfig = findProfile(folder, config);
        return true;
    }

    // A native Linux launcher can rename a file even if Wine denies
    // write sharing. Keep a visible marker until this game exits. Use
    // CREATE_NEW so we never remove another session's file.
    char lock[MAX_PATH];
    sprintf(lock, "%s\\playing.lock", root);
    g_profileLock = CreateFileA(lock, GENERIC_READ | GENERIC_WRITE | DELETE, 0,
                                NULL, CREATE_NEW, FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (g_profileLock == INVALID_HANDLE_VALUE)
        return false;

    sprintf(g_games, "%s\\Games", root);
    sprintf(g_generated, "%s\\random_maps", root);
    if (!ensureDirectory(g_games) || !ensureDirectory(g_generated)) {
        closeProfile();
        return false;
    }

    // A profile without a config stays vanilla for the whole process.
    // Keep a shared read handle so the launcher cannot replace a live
    // profile between campaign maps or when a game is reloaded.
    sprintf(g_config, "%s\\era.cfg", root);
    holdConfig();
    if (g_configFile == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_NOT_FOUND) {
        closeProfile();
        return false;
    }
    if (profileConfig() && !setupResourceDirectory()) {
        closeProfile();
        return false;
    }
    strcpy(g_profile, root);
    return true;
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

PendingSave::PendingSave(const char* destination)
    : m_destination(destination)
{
    // Use the slot's own directory so replacement never crosses volumes.
    const char* slash = strrchr(destination, '\\');
    if (!slash || slash == destination || slash - destination >= MAX_PATH - 14)
        throw TGzFile::TOpenFailure();
    char directory[MAX_PATH];
    memcpy(directory, destination, slash - destination);
    directory[slash - destination] = 0;
    if (!GetTempFileNameA(directory, "H3S", 0, m_temp))
        throw TGzFile::TOpenFailure();
}

PendingSave::~PendingSave()
{
    if (m_temp[0])
        DeleteFileA(m_temp);
}

bool PendingSave::commit(TGzFile& file)
{
    if (!file.close() || !MoveFileExA(m_temp, m_destination,
                                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return false;
    m_temp[0] = 0;
    return true;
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
