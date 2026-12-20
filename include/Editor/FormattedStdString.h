// A std::string built from a printf format, as the random dwellings name
// their levels and towns (Generator.cpp). It prints into a 4 KB static
// buffer and assigns the text.
#ifndef HOMM3_EDITOR_FORMATTEDSTDSTRING_H
#define HOMM3_EDITOR_FORMATTEDSTDSTRING_H

#include <stdarg.h>
#include <string>

#include "va.h"

class TFormattedStdString : public std::string {
public:
    TFormattedStdString(const char* format, ...)
    {
        va_list args;
        va_start(args, format);
        _formatV(format, args);
        va_end(args);
    }

private:
    void _formatV(const char* format, va_list args);
};

#endif
