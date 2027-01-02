// The four files an editor opened or saved last, newest first.
#ifndef HOMM3_EDITOR_RECENTFILES_H
#define HOMM3_EDITOR_RECENTFILES_H

#include "Platform/Utf8.h"
#include <vector>

#include "fixed_ints.h"

struct EditorSettings;

namespace dialogs {
struct CommandState;
}

class TRecentFiles {
public:
    enum { kMaxFiles = 4 };

    explicit TRecentFiles(const EditorSettings& settings);

    // Game paths (Platform/File.h).
    const std::vector<utf8::Text>& getFiles() const { return _m_files; }
    // A file as a menu shows it: its name alone if it lies in the folder, or
    // else its path, without the middle if that is long:
    //
    //     /home/gem/.local/share/homm3/Maps/Gem.h3c    /home/.../Maps/Gem.h3c
    utf8::Text getDisplayName(i32 index, const utf8::Text& folder) const;
    // The menu has an item for each: "1 Gem.h3c" and so on. Without any file
    // the first keeps the words it has and cannot be chosen.
    void showItem(i32 index, const utf8::Text& folder, dialogs::CommandState& state) const;
    // Puts the file first, wherever it was.
    void add(const utf8::Text& pathName);
    void remove(const utf8::Text& pathName);

private:
    void _erase(const utf8::Text& pathName);
    void _write() const;

    utf8::Text _m_fileName;
    std::vector<utf8::Text> _m_files;
};

#endif
