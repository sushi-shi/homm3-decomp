#include "Editor/RecentFiles.h"

#include <algorithm>

#include "Dialogs/Desktop.h"
#include "Dialogs/FileDialog.h"
#include "Dialogs/Layout.h"
#include "Dialogs/MainWindow.h"
#include "Platform/File.h"
#include "Platform/Utf8.h"
#include "Platform/Folder.h"
#include "Platform/Settings.h"

static std::string getName(i32 index)
{
    return "File" + std::to_string(index + 1);
}

TRecentFiles::TRecentFiles(const std::string& key) : _m_key(key)
{
    platform::Settings settings;
    if (!platform::openSettingsToRead(_m_key.c_str(), &settings))
        return;
    for (i32 index = 0; index < kMaxFiles; index++) {
        char pathName[4096] = "";
        u32 size = sizeof(pathName);
        if (platform::readSetting(settings, getName(index).c_str(), pathName, &size) && pathName[0] != '\0')
            _m_files.push_back(pathName);
    }
    platform::closeSettings(settings);
}

std::string TRecentFiles::getDisplayName(i32 index, const std::string& folder) const
{
    enum { kMaxLength = 30 };
    const std::string& pathName = _m_files[index];
    const size_t nameStart = pathName.find_last_of("\\/") + 1;
    std::string shown = pathName.substr(nameStart);
    if (!dialogs::Desktop::current().painter().isInPage() && pathName.compare(0, nameStart, folder) != 0) {
        const std::string path = platform::systemPathOf(pathName);
        // The first folder, then as many of the last ones as there is room for.
        const size_t firstEnd = path.find('/', 1);
        size_t rest = path.rfind('/');
        const std::string_view view(path);
        const size_t firstLength = utf8::count(view.substr(0, firstEnd));
        while (rest > firstEnd) {
            const size_t previous = path.rfind('/', rest - 1);
            if (previous <= firstEnd || firstLength + 4 + utf8::count(view.substr(previous)) > kMaxLength)
                break;
            rest = previous;
        }
        shown = utf8::count(path) <= kMaxLength || rest <= firstEnd
            ? path : path.substr(0, firstEnd) + "/..." + path.substr(rest);
    }
    return dialogs::captionShowing(shown);
}

void TRecentFiles::showItem(i32 index, const std::string& folder, dialogs::CommandState& state) const
{
    state.enabled = index < static_cast<i32>(_m_files.size());
    if (state.enabled)
        state.text = "&" + std::to_string(index + 1) + " " + getDisplayName(index, folder);
    else
        state.hidden = index > 0;
}

void TRecentFiles::_erase(const std::string& pathName)
{
    const auto isIt = [&pathName](const std::string& file) { return platform::isSameFile(file.c_str(), pathName.c_str()); };
    _m_files.erase(std::remove_if(_m_files.begin(), _m_files.end(), isIt), _m_files.end());
}

void TRecentFiles::add(const std::string& pathName)
{
    if (!utf8::valid(pathName.c_str()))
        return;
    _erase(pathName);
    _m_files.insert(_m_files.begin(), pathName);
    if (_m_files.size() > kMaxFiles)
        _m_files.pop_back();
    _write();
}

void TRecentFiles::remove(const std::string& pathName)
{
    _erase(pathName);
    _write();
}

// A name without a file has an empty text.
void TRecentFiles::_write() const
{
    platform::Settings settings;
    platform::createSettings(_m_key.c_str(), &settings);
    for (u32 index = 0; index < kMaxFiles; index++) {
        const std::string pathName = index < _m_files.size() ? _m_files[index] : std::string();
        platform::writeText(settings, getName(index).c_str(), pathName.c_str(), pathName.size() + 1);
    }
    platform::closeSettings(settings);
}
