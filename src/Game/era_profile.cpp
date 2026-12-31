#include "platform.h"
#include "era_profile.h"
#include "era.h"
#include "era_display.h"
#include "expansion.h"
#include "gzfile.h"
#include "Platform/File.h"
#include "Platform/Folder.h"
#include "Platform/Program.h"

#include <stdio.h>
#include <string.h>

namespace Era {

const char* const ProfileConfig = ".\\era.cfg";

static bool s_modded;

bool moddedProfile()
{
    return s_modded;
}

bool wideBattles()
{
    return s_modded && platform::environment("H3ERA_WIDE_BATTLES") == "1";
}

bool readFile(const char* path, std::string& data)
{
    data = "";
    FILE* file = platform::openFile(path, "rb");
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
    return platform::writeWholeFile(path, data);
}

bool setupProfile()
{
    // The launcher starts a profile once and leaves its files alone while
    // the game holds this one. A game that was started without it needs no lock.
    if (!platform::environment("H3ERA_PROFILE").empty() && !platform::holdFile(".\\playing.lock"))
        return false;
    // Remember this once, before the window seeds the scenario picker. A
    // profile without a config stays plain Complete for the whole process.
    s_modded = platform::fileExists(ProfileConfig);
    const std::string resources = platform::environment("H3ERA_RESOURCES");
    ResourceManager::SetExpansionDirectory(
        s_modded && !resources.empty() ? platform::gamePathOf(resources).c_str() : NULL);
    return true;
}

PendingSave::PendingSave(const char* destination)
    : m_destination(destination), m_temp(m_destination + ".new")
{
}

PendingSave::~PendingSave()
{
    if (!m_temp.empty() && platform::fileExists(m_temp.c_str()))
        platform::deleteFile(m_temp.c_str());
}

bool PendingSave::commit(TGzFile& file)
{
    if (!file.close() || !platform::replaceFile(m_temp.c_str(), m_destination.c_str()))
        return false;
    m_temp.erase();
    return true;
}

bool savePath(char* path, size_t size, const char* filename)
{
    static const char folder[] = ".\\Games\\";
    if (!filename || !*filename || strpbrk(filename, "\\/:*?\"<>|")
        || !strcmp(filename, ".") || !strcmp(filename, "..")
        || strlen(folder) + strlen(filename) >= size)
        return false;
    strcpy(path, folder);
    strcat(path, filename);
    return true;
}

}
