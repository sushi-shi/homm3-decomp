#include "Editor/RecentFiles.h"

#include <algorithm>

#include "Dialogs/Desktop.h"
#include "Dialogs/FileDialog.h"
#include "Dialogs/Layout.h"
#include "Dialogs/MainWindow.h"
#include "Platform/File.h"
#include "Platform/Folder.h"
#include "Platform/Settings.h"

TRecentFiles::TRecentFiles(platform::Settings& settings) : _m_settings(settings)
{
    for (const auto& path : settings.strings("files", "recent")) {
        if (!path.empty() && path.size() < 4096)
            _m_files.push_back(path);
        if (_m_files.size() == kMaxFiles)
            break;
    }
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
        while (rest > firstEnd && path.rfind('/', rest - 1) > firstEnd
               && firstEnd + 4 + path.size() - path.rfind('/', rest - 1) <= kMaxLength)
            rest = path.rfind('/', rest - 1);
        shown = path.size() <= kMaxLength || rest <= firstEnd ? path : path.substr(0, firstEnd) + "/..." + path.substr(rest);
    }
    return dialogs::captionShowing(dialogs::textOfPath(shown));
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

void TRecentFiles::_write() const
{
    _m_settings.setStrings("files", "recent", _m_files);
    _m_settings.save();
}
