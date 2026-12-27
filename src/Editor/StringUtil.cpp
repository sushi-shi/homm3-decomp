// The blank-text test.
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
