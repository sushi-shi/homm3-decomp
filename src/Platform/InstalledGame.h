// Where the installed game is, for a start that does not name it with
// HOMM3_DATA: a double click on a Mac, or the bare program on Linux.
#ifndef HOMM3_PLATFORM_INSTALLEDGAME_H
#define HOMM3_PLATFORM_INSTALLEDGAME_H

#include <string>

namespace platform::host {

// What keeps the folder from being an installed Heroes III Complete, or
// nothing. The check names the Data files that are missing.
std::string installedGameProblem(const std::string& folder);

// The folder chosen at an earlier start, else one in a usual place, else
// the one the player now chooses. A choice is remembered in the file
// installed-game of configFolder. Empty when the player gives up, or
// when nobody is there to ask.
std::string findInstalledGame(const std::string& configFolder, bool ask);

}

#endif
