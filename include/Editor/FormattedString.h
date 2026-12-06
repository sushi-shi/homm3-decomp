// FormattedString.h - a CString built from a printf format, as the dialogs
// label their per-player and per-slot controls. The variadic constructor
// is a __cdecl member taking its object on the stack. The class name is
// not recorded.
#ifndef HOMM3_EDITOR_FORMATTEDSTRING_H
#define HOMM3_EDITOR_FORMATTEDSTRING_H

#include <stdarg.h>

class TFormattedString : public CString {
public:
    TFormattedString(LPCTSTR lpszFormat, ...)
    {
        va_list argList;
        va_start(argList, lpszFormat);
        FormatV(lpszFormat, argList);
        va_end(argList);
    }
};

#endif
