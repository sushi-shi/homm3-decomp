// TFormattedStdString's formatter.
#include <stdarg.h>
#include <stdio.h>
#include <string>

#include "va.h"
#include "Editor/FormattedStdString.h"

// Prints into a 4 KB static buffer and assigns the text.
void TFormattedStdString::_formatV(const char* format, va_list args)
{
    static char buffer[4096];
    vsprintf(buffer, format, args);
    assign(buffer);
}
