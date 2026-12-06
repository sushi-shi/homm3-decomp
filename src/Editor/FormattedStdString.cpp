// The object includes no editor header but its own: none of the terrain
// masks' initializers open it, as they open every object that includes
// stdafx.h.
#include <stdarg.h>
#include <stdio.h>
#include <string>

#include "Editor/FormattedStdString.h"

// Prints into a 4 KB static buffer and assigns the text.
void TFormattedStdString::_formatV(const char* format, va_list args)
{
    static char buffer[4096];
    vsprintf(buffer, format, args);
    assign(buffer);
}
