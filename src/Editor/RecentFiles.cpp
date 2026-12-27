#include "Editor/RecentFiles.h"

#include <algorithm>

#include "Platform/Settings.h"

namespace {
const char kKey[] = "SOFTWARE\\New World Computing\\Heroes of Might and Magic\xae III Map Editor\\Recent File List";

std::string getEntryName(i32 number)
{
    return "File" + std::to_string(number + 1);
}
}

void TRecentFiles::load()
{
    platform::Settings settings;
    if (!platform::openSettingsToRead(kKey, &settings))
        return;
    _m_pathNames.clear();
    for (i32 number = 0; number < s_kMaxFiles; ++number) {
        char pathName[4096] = "";
        u32 size = sizeof(pathName);
        if (platform::readSetting(settings, getEntryName(number).c_str(), pathName, &size) && pathName[0] != '\0')
            _m_pathNames.push_back(pathName);
    }
    platform::closeSettings(settings);
}

void TRecentFiles::save() const
{
    platform::Settings settings;
    platform::createSettings(kKey, &settings);
    for (u32 number = 0; number < s_kMaxFiles; ++number) {
        const std::string pathName = number < _m_pathNames.size() ? _m_pathNames[number] : "";
        platform::writeText(settings, getEntryName(number).c_str(), pathName.c_str(), pathName.size() + 1);
    }
    platform::closeSettings(settings);
}

void TRecentFiles::add(const std::string& pathName)
{
    remove(pathName);
    _m_pathNames.insert(_m_pathNames.begin(), pathName);
    if (_m_pathNames.size() > s_kMaxFiles)
        _m_pathNames.pop_back();
}

void TRecentFiles::remove(const std::string& pathName)
{
    _m_pathNames.erase(std::remove(_m_pathNames.begin(), _m_pathNames.end(), pathName), _m_pathNames.end());
}
