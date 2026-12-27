// The files that either editor opened or saved last, the newest first. They are
// kept with the game's settings (Platform/Settings.h), under the key and the
// names that the original editors have in the registry: "File1" to "File4".
#ifndef HOMM3_EDITOR_RECENTFILES_H
#define HOMM3_EDITOR_RECENTFILES_H

#include <string>
#include <vector>

#include "fixed_ints.h"

namespace dialogs {
struct CommandState;
}

class TRecentFiles {
public:
    enum { kMaxFiles = 4 };

    explicit TRecentFiles(const std::string& key);

    // Game paths (Platform/File.h).
    const std::vector<std::string>& getFiles() const { return _m_files; }
    // A file as a menu shows it: its name alone if it lies in the folder, or
    // else its path, without the middle if that is long:
    //
    //     /home/gem/.local/share/homm3/Maps/Gem.h3c    /home/.../Maps/Gem.h3c
    std::string getDisplayName(i32 index, const std::string& folder) const;
    // The menu has an item for each: "1 Gem.h3c" and so on. Without any file
    // the first keeps the words it has and cannot be chosen.
    void showItem(i32 index, const std::string& folder, dialogs::CommandState& state) const;
    // Puts the file first, wherever it was.
    void add(const std::string& pathName);
    void remove(const std::string& pathName);

private:
    void _erase(const std::string& pathName);
    void _write() const;

    std::string _m_key;
    std::vector<std::string> _m_files;
};

#endif
