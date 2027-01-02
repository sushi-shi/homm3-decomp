// The game's file system on the host. C++17, platform only.
//
// The game names files the Windows way, relative to its current folder
// (".\DATA\h3bitmap.lod", or "*.GM1" after changeFolder("games")), or under
// the folder currentFolder reports, kGameFolder. Such a game path has two
// roots: the player's folder, which holds everything the game writes, and the
// installed game, which is only read.
//
//     game path        games\Save1.GM1
//     player's folder  ~/.local/share/homm3/games/Save1.GM1   written here
//     installed game   <HOMM3_DATA>/Games/save1.gm1           read if the
//                                                              first is absent
//
// Each component matches its directory entry without regard to ASCII
// case (an exact spelling wins). A path that starts with '/' is a host
// path and is only matched for case, as in the resource tests.
#ifndef HOMM3_PLATFORM_FILES_H
#define HOMM3_PLATFORM_FILES_H

#include <cstdint>
#include <ctime>
#include <optional>
#include <string>
#include <vector>

#include "fixed_ints.h"
#include "Platform/Utf8.h"

namespace platform::files {

// What currentFolder reports for the top of the game's folders.
extern const char kGameFolder[];

// The current folder of Platform/Folder.h.
std::string currentFolder();
bool changeFolder(const char* gamePath);

// The host path of an existing file or folder, or nothing if neither root
// has one.
std::optional<std::string> forReading(const char* gamePath);

// The host path to create or replace a file at: in the player's folder,
// with the spelling of the folders that exist and any that do not created.
// Without createsFolders the path alone.
std::string forWriting(const char* gamePath, bool createsFolders = true);

// Write beside the old file, then replace it only after the write succeeds.
bool replaceFile(const std::string& hostPath, const std::string& data);

// The host path of a file or folder in the installed game, whether it is there or
// not.
std::string installed(const char* gamePath);

// True when the host path is inside the installed game.
bool inInstalledGame(const std::string& hostPath);

// The entries of the folder of a pattern such as "Maps\*.h3m" whose
// names match its last component (* and ?, ASCII case ignored), from both
// roots; a name in the player's folder hides the same one installed.
struct Entry {
    utf8::Text name;
    std::string hostPath;
    bool directory = false;
    bool readOnly = false;
    std::uint64_t size = 0;
    std::time_t modified = 0;
};
std::vector<Entry> list(const char* gamePattern);

// The modification time to report for a file: its own, or under an input
// replay the replay's fixed day.
std::time_t modified(std::time_t onDisk);

// The host descriptor of a handle of Platform/OpenFile.h, or -1.
i32 descriptor(void* file);

// Wildcard match as the Windows file functions do it for these names.
bool matches(const char* pattern, const char* name);

}

#endif
