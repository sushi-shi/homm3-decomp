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

static utf8::Text getName(i32 index)
{
    return "File" + utf8::Text::number(index + 1);
}

TRecentFiles::TRecentFiles(const utf8::Text& key) : _m_key(key)
{
    platform::Settings settings;
    if (!platform::openSettingsToRead(_m_key.c_str(), &settings))
        return;
    for (i32 index = 0; index < kMaxFiles; index++) {
        char pathName[4096] = "";
        u32 size = sizeof(pathName);
        if (platform::readSetting(settings, getName(index).c_str(), pathName, &size) && pathName[0] != '\0')
            _m_files.push_back(utf8::Text::fromBytes(pathName));
    }
    platform::closeSettings(settings);
}

utf8::Text TRecentFiles::getDisplayName(i32 index, const utf8::Text& folder) const
{
    enum { kMaxLength = 30 };
    const utf8::Text& pathName = _m_files[index];
    const size_t nameStart = pathName.findLastOf("\\/") + 1;
    utf8::Text shown = pathName.substr(nameStart);
    if (!dialogs::Desktop::current().painter().isInPage() && pathName.substr(0, nameStart) != folder) {
        const utf8::Text path = platform::systemPathOf(pathName);
        // The first folder, then as many of the last ones as there is room for.
        const size_t firstEnd = path.find('/', 1);
        size_t rest = path.rfind('/');
        const std::string_view view(path.bytes());
        const size_t firstLength = utf8::count(view.substr(0, firstEnd));
        while (rest > firstEnd) {
            const size_t previous = path.rfind('/', rest - 1);
            if (previous <= firstEnd || firstLength + 4 + utf8::count(view.substr(previous)) > kMaxLength)
                break;
            rest = previous;
        }
        shown = path.characters() <= kMaxLength || rest <= firstEnd
            ? path : path.substr(0, firstEnd) + "/..." + path.substr(rest);
    }
    return dialogs::captionShowing(shown);
}

void TRecentFiles::showItem(i32 index, const utf8::Text& folder, dialogs::CommandState& state) const
{
    state.enabled = index < static_cast<i32>(_m_files.size());
    if (state.enabled)
        state.text = "&" + utf8::Text::number(index + 1) + " " + getDisplayName(index, folder);
    else
        state.hidden = index > 0;
}

void TRecentFiles::_erase(const utf8::Text& pathName)
{
    const auto isIt = [&pathName](const utf8::Text& file) { return platform::isSameFile(file.c_str(), pathName.c_str()); };
    _m_files.erase(std::remove_if(_m_files.begin(), _m_files.end(), isIt), _m_files.end());
}

void TRecentFiles::add(const utf8::Text& pathName)
{
    _erase(pathName);
    _m_files.insert(_m_files.begin(), pathName);
    if (_m_files.size() > kMaxFiles)
        _m_files.pop_back();
    _write();
}

void TRecentFiles::remove(const utf8::Text& pathName)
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
        const utf8::Text pathName = index < _m_files.size() ? _m_files[index] : utf8::Text();
        platform::writeText(settings, getName(index).c_str(), pathName.c_str(), pathName.size() + 1);
    }
    platform::closeSettings(settings);
}
