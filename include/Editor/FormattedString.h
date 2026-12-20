// A CString built from a resource ID or a printf format, for the dialogs'
// per-player and per-slot controls.
#ifndef HOMM3_EDITOR_FORMATTEDSTRING_H
#define HOMM3_EDITOR_FORMATTEDSTRING_H

#include <stdarg.h>

#include "va.h"

class TFormattedString : public CString {
public:
    explicit TFormattedString(UINT id) : CString(MAKEINTRESOURCE(id)) {}

    TFormattedString(LPCTSTR lpszFormat, ...)
    {
        va_list argList;
        va_start(argList, lpszFormat);
        FormatV(lpszFormat, argList);
        va_end(argList);
    }
};

#endif
