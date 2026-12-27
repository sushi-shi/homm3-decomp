// TFormattedStdString's formatter.
#include <stdarg.h>
#include <stdio.h>
#include <string>

#include "Editor/FormattedStdString.h"

// Print twice: once for the length, once into the string itself.
void TFormattedStdString::_formatV(const char* format, va_list args)
{
    va_list measuredArgs;
    va_copy(measuredArgs, args);
    resize(vsnprintf(NULL, 0, format, measuredArgs));
    va_end(measuredArgs);
    vsnprintf(&(*this)[0], size() + 1, format, args);
}
