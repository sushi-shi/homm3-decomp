// Where the installed game is, for a start that does not name it with
// HOMM3_DATA: a double click on a Mac, or the bare program on Linux.
#ifndef HOMM3_PLATFORM_INSTALLEDGAME_H
#define HOMM3_PLATFORM_INSTALLEDGAME_H

#include "../Hosted/System.h"

#include <filesystem>
#include <optional>
#include <string>
#include <variant>

namespace platform::desktop {

// A folder with an installed Heroes III Complete in it.
class InstalledGame {
public:
    // Why a folder is none, in a sentence for the player.
    using Problem = std::string;

    // The only way to one, from the folder a person named (Host.h). The
    // problem lists the Data files that are missing.
    static std::variant<InstalledGame, Problem> in(const std::filesystem::path& named);

    const std::filesystem::path& folder() const { return m_folder; }

private:
    explicit InstalledGame(std::filesystem::path folder);

    std::filesystem::path m_folder;
};

// The folder the player chose at an earlier start, else one in a usual
// place, else the one the player now chooses. A choice is remembered in the
// file installed-game of configFolder. Nothing when the player gives up, or
// when nobody is there to ask.
std::optional<InstalledGame> findInstalledGame(const std::filesystem::path& configFolder,
                                               system::Ask ask);

}

#endif
