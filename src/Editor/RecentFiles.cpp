#include "Editor/RecentFiles.h"

#include <algorithm>

#include "Dialogs/Desktop.h"
#include "Dialogs/FileDialog.h"
#include "Dialogs/Layout.h"
#include "Dialogs/MainWindow.h"
#include "Platform/File.h"
#include "Platform/Utf8.h"
#include "Platform/Folder.h"
#include "Editor/EditorSettings.h"

TRecentFiles::TRecentFiles(const EditorSettings& settings)
    : _m_fileName(settings.fileName), _m_files(settings.recentFiles.get())
{
    if (_m_files.size() > kMaxFiles) {
        settings.recentFiles.warn("has too many entries. Ignoring the excess.");
        _m_files.resize(kMaxFiles);
    }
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
    const auto isIt = [&pathName](const utf8::Text& file) { return platform::isSameFile(file, pathName); };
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

void TRecentFiles::_write() const
{
    EditorSettings settings(_m_fileName);
    settings.recentFiles.set(_m_files);
    settings.save();
}
