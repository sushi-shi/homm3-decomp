// The texts of the dialogs are bytes in a code page (Platform/CodePages.h).
// The window and the names of files have Unicode.
#ifndef HOMM3_DIALOGS_UNICODE_H
#define HOMM3_DIALOGS_UNICODE_H

#include "fixed_ints.h"

#include <string>

namespace dialogs {

// A box, U+FFFD, for a byte that the code page does not have.
std::string toUtf8(const std::string& text, i32 codePage);
// A "?" for a character that the code page lacks. Bytes that are no UTF-8 stay
// as they are: the name of a file on Linux can have any.
std::string fromUtf8(const std::string& utf8, i32 codePage);

}

#endif
