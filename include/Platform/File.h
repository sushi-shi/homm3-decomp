#ifndef HOMM3_PLATFORM_FILE_H
#define HOMM3_PLATFORM_FILE_H

#include <stddef.h>
#include <stdio.h>
#include "Platform/Utf8.h"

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

// The path from the top: a relative one starts at the current folder
// (Folder.h). "." and ".." are taken out and a separator at the end stays.
// Nothing on disk is consulted. The editors get backslashes and the game
// slashes:
//
//     .\DATA\ in the folder C:\HEROES3    C:/HEROES3/DATA/
//     .\DATA\ in its folder Maps          C:/HEROES3/Maps/DATA/
//     /games/h3/./DATA\, a host path      /games/h3/DATA/
utf8::Text PLATFORM_CALL absolutePath(utf8::View path);

// System dialogs return system paths. The game uses game paths, resolved
// back to their spelling on disk for system libraries. Each component
// matches exactly or, failing that, in ASCII letter case if unambiguous.
// A missing component keeps its spelling for creation.
//
//     gamePathOf("C:\Maps\Gem.h3c")       /C:/Maps/Gem.h3c
//     gamePathOf("/home/gem/Gem.h3c")     the same
//     systemPathOf("maps\gem.h3m")        <installed game>/Maps/Gem.h3m
utf8::Text PLATFORM_CALL gamePathOf(const utf8::Text& systemPath);
utf8::Text PLATFORM_CALL systemPathOf(utf8::View gamePath);

// fopen of the resolved path, with fopen's modes.
FILE* PLATFORM_CALL openFile(utf8::View path, const char* mode);

// The game is about to load an item of an archive, which can take a while:
// the player must see what was drawn before.
void PLATFORM_CALL beforeLoading();

}

#endif
