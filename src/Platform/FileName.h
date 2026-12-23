// The names of files in a browser. C++17, platform only.
//
// The game's names are bytes of a code page, and the port writes them on
// Linux as they are. The page's file system has Unicode names and reads the
// program's as UTF-8; it would replace each byte of a Russian name with the
// same character, and two saved games with names of one length would be one
// file. So a byte stands for the character of its number there:
//
//     the game      CD CE C2 DB C9 .GM1            "НОВЫЙ" in 1251
//     the page      U+00CD U+00CE U+00C2 ... .GM1
//
// A name with characters above U+00FF, which is of a file the player brought,
// is its UTF-8 bytes to the game, as on Linux.
#ifndef HOMM3_PLATFORM_FILENAME_H
#define HOMM3_PLATFORM_FILENAME_H

#include <string>

namespace platform::files {

// The page's name, in UTF-8, of a name of the game, and back.
std::string pageName(const std::string& gameName);
std::string nameFromPage(const std::string& pageName);

}

#endif
