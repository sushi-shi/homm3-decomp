#include "platform.h"

#include "gamefolders.h"

#include <direct.h>
#include <string.h>

namespace {

// The longest map name kept in a folder name.
const size_t MAP_FOLDER_NAME_LENGTH = 247;

bool IsForbiddenInFileNames(char c)
{
    return c != '\0' && strchr("\"*/:<>?\\|", c) != NULL;
}

} // namespace

std::string FileSystemName(const char* name)
{
    std::string result(name ? name : "");
    for (size_t i = 0; i < result.size(); ++i) {
        if (IsForbiddenInFileNames(result[i]))
            result[i] = '_';
    }
    while (!result.empty() && result[result.size() - 1] == ' ')
        result.erase(result.size() - 1);
    return result;
}

std::string MapSaveFolder(const char* mapName)
{
    std::string name(mapName ? mapName : "");
    if (name.size() > MAP_FOLDER_NAME_LENGTH)
        name.erase(MAP_FOLDER_NAME_LENGTH);
    return FileSystemName(name.c_str());
}

// Each level in turn: games, games\Random, games\Random\2026.12.22 ...
void CreateFolderPath(const std::string& path)
{
    for (size_t i = 0; i < path.size(); ++i) {
        if (path[i] == '\\' && i > 0)
            CreateDirectoryA(path.substr(0, i).c_str(), NULL);
    }
    if (!path.empty())
        CreateDirectoryA(path.c_str(), NULL);
}

void LeaveFolder(const char* path)
{
    if (!path || !path[0])
        return;
    chdir("..");
    for (const char* c = path; *c; ++c) {
        if (*c == '\\' && c[1])
            chdir("..");
    }
}

std::string FolderPath(const std::string& folder, const std::string& name)
{
    if (folder.empty())
        return name;
    if (name.empty())
        return folder;
    return folder + "\\" + name;
}
