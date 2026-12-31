#include "gamefolders.h"

#include <string.h>

#include "Platform/Folder.h"

namespace {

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

void CreateFolderPath(const std::string& path)
{
    if (!path.empty())
        platform::playersFolder(path.c_str());
}

void LeaveFolder(const char* path)
{
    if (!path || !path[0])
        return;
    platform::changeFolder("..");
    for (const char* c = path; *c; ++c) {
        if (*c == '\\' && c[1])
            platform::changeFolder("..");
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
