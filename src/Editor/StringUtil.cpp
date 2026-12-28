// The blank-text test and the replacement of line ends.
#include "Editor/common.h"

#include <ctype.h>

#include "Editor/StringUtil.h"

// The original passes each char sign-extended, so it looks a character
// above 127 up in front of the runtime's character table, where some of them
// happen to read as white space. Here only the table's own white space
// counts.
bool _isspace(const string& text)
{
    for (string::const_iterator pChar = text.begin(); pChar != text.end(); ++pChar)
        if (!isspace(static_cast<u8>(*pChar)))
            return false;
    return true;
}

void replaceAll(string& text, const string& from, const string& to)
{
    for (size_t at = text.find(from); at != string::npos; at = text.find(from, at + to.size()))
        text.replace(at, from.size(), to);
}
