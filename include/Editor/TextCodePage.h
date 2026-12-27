// The code page of the texts that an editor shows (dialogs::Desktop). Both
// editors have it.
//
//     the open file names a page, or its letters tell it    that page, as in the game
//     they do not, or the map or campaign is new            that of the system's language
//
// The original programs took the page of the player's Windows for all of them.
#ifndef HOMM3_EDITOR_TEXTCODEPAGE_H
#define HOMM3_EDITOR_TEXTCODEPAGE_H

#include <string>

// Takes the page of a map or campaign, by its game path (Platform/File.h).
// False if nothing tells it; the page then stays as it is.
bool useCodePageOf(const std::string& pathName);
void useSystemCodePage();

#endif
