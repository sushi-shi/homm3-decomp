// The names of files where a name is text. C++17, platform only.
//
// The game's names are bytes of a code page, and the port writes them on
// Linux as they are. A Mac's volumes and a page's file system have Unicode
// names and take the program's for UTF-8. A Mac refuses a Russian name's
// bytes; a page replaces each with the same character, and two saved games
// with names of one length would be one file. So a byte stands for the
// character of its number there:
//
//     the game      CD CE C2 DB C9 .GM1            "НОВЫЙ" in 1251
//     the host      U+00CD U+00CE U+00C2 ... .GM1
//
// A name with characters above U+00FF, which is of a file the player brought,
// is its UTF-8 bytes to the game, as on Linux.
#ifndef HOMM3_PLATFORM_FILENAME_H
#define HOMM3_PLATFORM_FILENAME_H

#include <string>

namespace platform::files {

// The host's name, in UTF-8, of a name of the game, and back.
std::string utf8Name(const std::string& gameName);
std::string nameFromUtf8(const std::string& hostName);

}

#endif
