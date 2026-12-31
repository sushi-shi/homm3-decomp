#ifndef HOMM3_GAMEFOLDERS_H
#define HOMM3_GAMEFOLDERS_H

#include <string>

// The game keeps its files in folders of the game directory:
//
//     maps\           scenarios
//     games\          saved games
//     random_maps\    generated maps
//     data\           network transfer files
//
// The HD edition lists the folders inside MAPS and GAMES in the scenario
// and saved-game windows, and the player can save into one and load from
// one. Its daily saves go into a folder of GAMES named after the map:
//
//     games\
//       AUTOSAVE.GM1          the game's own autosave
//       Arrogance\
//         111.GM1             month 1, week 1, day 1
//         112.GM1

// A name made fit for a file or folder: each character that Windows does
// not allow in file names (" * / : < > ? \ |) becomes '_', so that the file
// can go to a player on any system, and spaces at the end are dropped.
std::string FileSystemName(const char* name);

// Create a folder and every folder above it that is missing. A failure
// is not reported: the save into it fails instead.
void CreateFolderPath(const std::string& path);

// Change back from a folder entered with platform::changeFolder: one level
// up for each part of its relative path.
void LeaveFolder(const char* path);

// Join a folder and a name with a backslash; an empty folder leaves the
// name alone.
std::string FolderPath(const std::string& folder, const std::string& name);

#endif
