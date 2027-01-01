#ifndef HOMM3_PLATFORM_FILE_H
#define HOMM3_PLATFORM_FILE_H

#include <stddef.h>
#include <stdio.h>
#include <string>

#include "PlatformTypes.h"

// The game names its files the way Windows does: with either separator
// and in any letter case, as in ".\DATA\h3bitmap.lod" for the file
// installed as "Data/H3bitmap.lod". Shared game code opens such a path
// with openFile.
//
//     game path     .\DATA\h3bitmap.lod
//     components    .   DATA       h3bitmap.lod
//     on disk       .   Data       H3bitmap.lod      (one match each)
namespace platform {

// Writes the spelling that the system's own calls take into buffer.
// Backslashes become slashes, and each component takes the spelling that
// exists in its directory: the exact one first, otherwise the only one that
// differs in ASCII letter case. The result is false when a component is
// missing or ambiguous; the rest of the path then keeps the spelling it was
// given, which is the name a new file is created under. It is also false
// when the result does not fit in size bytes.
bool PLATFORM_CALL resolvePath(const char* path, char* buffer, size_t size);

// The path from the top: a relative one starts at the current folder
// (Folder.h). "." and ".." are taken out and a separator at the end stays.
// Nothing on disk is consulted. The editors get backslashes and the game
// slashes:
//
//     .\DATA\ in the folder C:\HEROES3    C:/HEROES3/DATA/
//     .\DATA\ in its folder Maps          C:/HEROES3/Maps/DATA/
//     /games/h3/./DATA\, a host path      /games/h3/DATA/
std::string PLATFORM_CALL absolutePath(const char* path);

// The game path of a file that the system names, as its dialogs do, and the
// system's name for the file of a game path, which opens it:
//
//     gamePathOf("C:\Maps\Gem.h3c")       /C:/Maps/Gem.h3c
//     gamePathOf("/home/gem/Gem.h3c")     the same
//     systemPathOf("maps\gem.h3m")        <installed game>/Maps/Gem.h3m
std::string PLATFORM_CALL gamePathOf(const std::string& systemPath);
std::string PLATFORM_CALL systemPathOf(const std::string& gamePath);

// A filename for a UTF-8 text file. Keep Unicode names as they are.
// Where a filename contains arbitrary bytes, use one character per byte.
std::string PLATFORM_CALL fileNameForText(const std::string& name);

// fopen of the resolved path, with fopen's modes.
FILE* PLATFORM_CALL openFile(const char* path, const char* mode);

// The game is about to load an item of an archive, which can take a while:
// the player must see what was drawn before.
void PLATFORM_CALL beforeLoading();

}

#endif
