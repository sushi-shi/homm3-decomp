// The four files an editor opened or saved last, newest first.
#ifndef HOMM3_EDITOR_RECENTFILES_H
#define HOMM3_EDITOR_RECENTFILES_H

#include <string>
#include <vector>

#include "fixed_ints.h"

namespace platform {
class Settings;
}

namespace dialogs {
struct CommandState;
}

class TRecentFiles {
public:
    enum { kMaxFiles = 4 };

    explicit TRecentFiles(platform::Settings& settings);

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

    platform::Settings& _m_settings;
    std::vector<std::string> _m_files;
};

#endif
